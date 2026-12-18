/* ============================================================
   app.js —— 前端逻辑（原生 JS，无框架）
   老师端：成绩录入 / 学生 / 课程 / 班级 / 公告 / 设置
   学生端：我的成绩 / 公告 / 设置
   数据全部来自 C 服务器，每 3 秒检查一次版本号，实现实时同步。
   ============================================================ */

const state = {
  me: null,
  classes: [],
  courses: [],
  students: [],
  scores: [],
  announces: [],
  analysis: [],
  summary: null,
  version: 0,
  tab: 'dashboard',
  currentCourse: 0,
  courseFilter: '',
  dirty: false
};

const $ = (sel, root = document) => root.querySelector(sel);
const $$ = (sel, root = document) => Array.from(root.querySelectorAll(sel));

function esc(v) {
  return String(v == null ? '' : v).replace(/[&<>"']/g, c => ({
    '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
  }[c]));
}

function fmtScore(v) {
  return (Math.abs(v - Math.round(v)) < 0.05) ? String(Math.round(v)) : v.toFixed(1);
}

/* ---------------- 网络请求 ---------------- */

async function api(path, data) {
  const isPost = data !== undefined && data !== null;
  const opt = { method: isPost ? 'POST' : 'GET', headers: {} };
  if (isPost) {
    opt.headers['Content-Type'] = 'application/x-www-form-urlencoded';
    opt.body = new URLSearchParams(data).toString();
  }
  let res;
  try {
    res = await fetch(path, opt);
  } catch (e) {
    toast('无法连接服务器，请确认服务已启动');
    return { ok: false, msg: '网络错误' };
  }
  if (res.status === 401) {
    state.me = null;
    showLogin();
    throw new Error('未登录');
  }
  const json = await res.json();
  if (!json.ok && json.msg) toast(json.msg);
  return json;
}

function applyData(r) {
  state.me = r.me;
  state.classes = r.classes || [];
  state.courses = r.courses || [];
  state.students = r.students || [];
  state.scores = r.scores || [];
  state.announces = r.announces || [];
  state.analysis = r.analysis || [];
  state.summary = r.summary || null;
  state.version = r.version;
  state.dirty = false;
  $('#syncBar').hidden = true;
}

async function loadAll(silent) {
  const r = await api('/api/bootstrap');
  if (!r.ok) return;
  applyData(r);
  renderAll();
}

/* ---------------- 提示 / 弹窗 ---------------- */

let toastTimer = null;
function toast(msg) {
  const el = $('#toast');
  el.textContent = msg;
  el.classList.add('show');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => el.classList.remove('show'), 2200);
}

let modalOnOk = null;

function openModal(title, bodyHtml, onOk, okText) {
  $('#modalTitle').textContent = title;
  $('#modalBody').innerHTML = bodyHtml;
  $('#modalOk').textContent = okText || '保存';
  $('#modal').hidden = false;
  modalOnOk = onOk || null;
}

function closeModal() {
  $('#modal').hidden = true;
  modalOnOk = null;
}

$('#modalCancel').addEventListener('click', closeModal);
$('#modal').addEventListener('click', e => { if (e.target.id === 'modal') closeModal(); });
$('#modalOk').addEventListener('click', async () => {
  if (!modalOnOk) { closeModal(); return; }
  const btn = $('#modalOk');
  btn.disabled = true;
  try {
    const keep = await modalOnOk();
    if (keep !== false) closeModal();
  } catch (e) {
    /* api() 已经提示过错误 */
  } finally {
    btn.disabled = false;
  }
});

function confirmDialog(title, text, onYes, danger) {
  openModal(title,
    '<p style="color:#475569;font-size:14px;line-height:1.8">' + esc(text) + '</p>',
    async () => { await onYes(); },
    danger ? '删除' : '确认');
}

/* ---------------- 登录 / 退出 ---------------- */

let loginRole = 'teacher';

$('#roleSeg').addEventListener('click', e => {
  const btn = e.target.closest('.seg-btn');
  if (!btn) return;
  loginRole = btn.dataset.role;
  $$('#roleSeg .seg-btn').forEach(b => b.classList.toggle('active', b === btn));
  $('#loginHint').textContent = loginRole === 'teacher'
    ? '演示账号：老师 cao / 123456'
    : '演示账号：326195000x1 / 123456（学号即账号）';
  $('#loginAccount').placeholder = loginRole === 'teacher' ? '老师账号：cao' : '学生学号，如 326195000x1';
  $('#loginAccount').focus();
});

async function doLogin() {
  const account = $('#loginAccount').value.trim();
  const password = $('#loginPassword').value;
  if (!account) { toast('请输入账号'); return; }

  const btn = $('#loginBtn');
  btn.disabled = true;
  btn.textContent = '登录中…';
  try {
    const r = await api('/api/login', { role: loginRole, account, password });
    if (!r.ok) return;
    state.tab = r.me.role === 'teacher' ? 'dashboard' : 'scores';
    state.currentCourse = 0;
    await loadAll(true);
    showApp();
    toast('欢迎，' + r.me.name);
  } catch (e) {
    /* 忽略：错误信息已提示 */
  } finally {
    btn.disabled = false;
    btn.textContent = '登 录';
  }
}

$('#loginBtn').addEventListener('click', doLogin);
$('#loginPassword').addEventListener('keydown', e => { if (e.key === 'Enter') doLogin(); });
$('#loginAccount').addEventListener('keydown', e => { if (e.key === 'Enter') doLogin(); });

$('#logoutBtn').addEventListener('click', async () => {
  try { await fetch('/api/logout', { method: 'POST' }); } catch (e) {}
  state.me = null;
  showLogin();
  toast('已退出登录');
});

function showLogin() {
  $('#appView').hidden = true;
  $('#loginView').hidden = false;
  $('#loginPassword').value = '';
}

function showApp() {
  $('#loginView').hidden = true;
  $('#appView').hidden = false;
  renderAll();
}

/* ---------------- 标签页 ---------------- */

const TABS = {
  teacher: [
    { key: 'dashboard', label: '学情看板' },
    { key: 'scores', label: '成绩录入' },
    { key: 'students', label: '学生管理' },
    { key: 'courses', label: '课程管理' },
    { key: 'classes', label: '班级管理' },
    { key: 'announces', label: '公告' },
    { key: 'settings', label: '账号设置' }
  ],
  student: [
    { key: 'scores', label: '我的成绩' },
    { key: 'announces', label: '公告' },
    { key: 'settings', label: '账号设置' }
  ]
};

function renderTabs() {
  const tabs = TABS[state.me.role];
  $('#tabs').innerHTML = tabs.map(t =>
    '<button class="tab' + (t.key === state.tab ? ' active' : '') + '" data-tab="' + t.key + '">' + t.label + '</button>'
  ).join('');
}

$('#tabs').addEventListener('click', e => {
  const btn = e.target.closest('.tab');
  if (!btn) return;
  state.tab = btn.dataset.tab;
  state.dirty = false;
  renderAll();
});

/* ---------------- 总渲染 ---------------- */

function renderAll() {
  if (!state.me) return;
  $('#whoName').textContent = state.me.name;
  $('#whoMeta').textContent = state.me.role === 'teacher'
    ? '老师端 · 账号 ' + state.me.account
    : '学生端 · ' + state.me.class + ' · 学号 ' + state.me.sid;

  const allowed = TABS[state.me.role].map(t => t.key);
  if (!allowed.includes(state.tab)) state.tab = state.me.role === 'teacher' ? 'dashboard' : 'scores';

  renderTabs();

  if (state.me.role === 'teacher') {
    if (state.tab === 'dashboard') renderTeacherDashboard();
    else if (state.tab === 'scores') renderTeacherScores();
    else if (state.tab === 'students') renderTeacherStudents();
    else if (state.tab === 'courses') renderTeacherCourses();
    else if (state.tab === 'classes') renderTeacherClasses();
    else if (state.tab === 'announces') renderAnnounces(true);
    else renderSettings();
  } else {
    if (state.tab === 'scores') renderStudentScores();
    else if (state.tab === 'announces') renderAnnounces(false);
    else renderSettings();
  }
}

/* ---------------- 通用片段 ---------------- */

function classOptions(selected) {
  if (!state.classes.length) return '<option value="">（请先创建班级）</option>';
  return state.classes.map(c =>
    '<option value="' + esc(c.code) + '"' + (c.code === selected ? ' selected' : '') + '>' +
    esc(c.code) + ' · ' + esc(c.name) + '</option>'
  ).join('');
}

function emptyCard(title, sub, actionHtml) {
  return '<div class="card"><div class="empty"><b>' + esc(title) + '</b>' +
    esc(sub || '') + (actionHtml ? '<div style="margin-top:16px">' + actionHtml + '</div>' : '') +
    '</div></div>';
}

/* ---------------- 学情分析工具 ---------------- */

const DIMENSIONS = ['编程基础', '算法思维', '硬件实践', '网络通信', '系统能力', '创新实践'];

function average(list) {
  return list.length ? list.reduce((a, b) => a + b, 0) / list.length : 0;
}

function scoreGpa(score) {
  if (score >= 90) return 4.0;
  if (score >= 85) return 3.7;
  if (score >= 82) return 3.3;
  if (score >= 78) return 3.0;
  if (score >= 75) return 2.7;
  if (score >= 72) return 2.3;
  if (score >= 68) return 2.0;
  if (score >= 64) return 1.5;
  if (score >= 60) return 1.0;
  return 0;
}

function gradeLabel(score) {
  if (score >= 90) return '优秀';
  if (score >= 80) return '良好';
  if (score >= 70) return '中等';
  if (score >= 60) return '合格';
  return '待提升';
}

function distributionHtml(values) {
  const buckets = [
    { label: '90-100', count: values.filter(v => v >= 90).length, color: '#10b981' },
    { label: '80-89', count: values.filter(v => v >= 80 && v < 90).length, color: '#22c55e' },
    { label: '70-79', count: values.filter(v => v >= 70 && v < 80).length, color: '#0ea5e9' },
    { label: '60-69', count: values.filter(v => v >= 60 && v < 70).length, color: '#f59e0b' },
    { label: '0-59', count: values.filter(v => v < 60).length, color: '#ef4444' }
  ];
  const max = Math.max(1, ...buckets.map(b => b.count));
  return '<div class="distribution">' + buckets.map(b =>
    '<div class="dist-row"><span>' + b.label + '</span>' +
    '<div class="dist-track"><i style="width:' + (b.count / max * 100) + '%;background:' + b.color + '"></i></div>' +
    '<b>' + b.count + ' 人</b></div>'
  ).join('') + '</div>';
}

function studentAverages() {
  return state.students.map(s => {
    const own = state.scores.filter(g => g.sid === s.sid);
    let sum = 0, credit = 0;
    own.forEach(g => {
      const c = state.courses.find(x => x.id === g.course);
      if (!c) return;
      sum += g.score * c.credit;
      credit += c.credit;
    });
    return { student: s, count: own.length, avg: credit ? sum / credit : null };
  }).sort((a, b) => (b.avg || 0) - (a.avg || 0));
}

/* 纯 SVG 六维雷达图，不需要联网加载图表库 */
function radarSvg(rows) {
  const cx = 200, cy = 158, radius = 102;
  const point = (ratio, i, extra) => {
    const angle = -Math.PI / 2 + i * Math.PI / 3;
    const r = (extra || radius) * ratio;
    return [cx + Math.cos(angle) * r, cy + Math.sin(angle) * r];
  };
  const polygon = values => values.map((v, i) => {
    const p = point(Math.max(0, Math.min(100, v || 0)) / 100, i);
    return p[0].toFixed(1) + ',' + p[1].toFixed(1);
  }).join(' ');

  const ownValues = [], classValues = [];
  DIMENSIONS.forEach((name, dim) => {
    const selected = rows.filter(r => r.course.dimension === dim && r.score !== null);
    ownValues.push(selected.length ? average(selected.map(r => r.score)) : 0);
    const stats = selected.map(r => state.analysis.find(a => a.course === r.course.id)).filter(Boolean);
    classValues.push(stats.length ? average(stats.map(a => a.avg)) : 0);
  });

  let html = '<svg class="radar" viewBox="0 0 400 326" role="img" aria-label="六维能力雷达图">';
  html += '<defs><linearGradient id="radarFill" x1="0" y1="0" x2="1" y2="1">' +
    '<stop offset="0" stop-color="#4f46e5" stop-opacity=".5"/><stop offset="1" stop-color="#0ea5e9" stop-opacity=".18"/>' +
    '</linearGradient></defs>';
  [0.25, 0.5, 0.75, 1].forEach(level => {
    html += '<polygon class="radar-grid" points="' + polygon([100,100,100,100,100,100].map(() => level * 100)) + '"/>';
  });
  for (let i = 0; i < 6; i++) {
    const p = point(1, i);
    html += '<line class="radar-axis" x1="' + cx + '" y1="' + cy + '" x2="' + p[0] + '" y2="' + p[1] + '"/>';
  }
  if (classValues.some(Boolean)) {
    html += '<polygon class="radar-class" points="' + polygon(classValues) + '"/>';
  }
  if (ownValues.some(Boolean)) {
    html += '<polygon class="radar-own" points="' + polygon(ownValues) + '"/>';
    ownValues.forEach((v, i) => {
      if (!v) return;
      const p = point(v / 100, i);
      html += '<circle class="radar-point" cx="' + p[0] + '" cy="' + p[1] + '" r="3.5"/>';
    });
  }
  DIMENSIONS.forEach((name, i) => {
    const p = point(1, i, radius + 34);
    const value = ownValues[i] ? fmtScore(ownValues[i]) : '—';
    html += '<text class="radar-label" x="' + p[0] + '" y="' + p[1] + '" text-anchor="middle">' + name +
      '<tspan x="' + p[0] + '" dy="15">' + value + '</tspan></text>';
  });
  return html + '</svg>';
}

/* ---------------- 老师：学情看板 ---------------- */

function renderTeacherDashboard() {
  const values = state.scores.map(g => g.score);
  const leaderboard = studentAverages();
  const published = state.courses.filter(c => c.published).length;
  const failList = [];
  state.scores.forEach(g => {
    if (g.score >= 60) return;
    const s = state.students.find(x => x.sid === g.sid);
    const c = state.courses.find(x => x.id === g.course);
    if (s && c) failList.push({ student: s, course: c, score: g.score });
  });

  const courseRows = state.courses.map(c => {
    const gs = state.scores.filter(g => g.course === c.id);
    const vals = gs.map(g => g.score);
    const pass = vals.length ? vals.filter(v => v >= 60).length / vals.length * 100 : 0;
    return '<tr><td><b>' + esc(c.name) + '</b><div class="course-meta">' + esc(c.class) + ' · ' +
      DIMENSIONS[c.dimension] + '</div></td>' +
      '<td>' + gs.length + ' 人</td><td>' + (vals.length ? fmtScore(average(vals)) : '—') + '</td>' +
      '<td>' + (vals.length ? fmtScore(pass) + '%' : '—') + '</td>' +
      '<td>' + (c.published ? '<span class="badge green">已发布</span>' : '<span class="badge amber">草稿</span>') + '</td>' +
      '<td><button class="btn soft sm" data-course="' + c.id + '">录入 / 发布</button></td></tr>';
  }).join('');

  const leaders = leaderboard.filter(x => x.avg !== null).slice(0, 5).map((x, i) =>
    '<div class="leader-row"><span class="leader-rank rank-' + (i + 1) + '">' + (i + 1) + '</span>' +
    '<div class="leader-info"><b>' + esc(x.student.name) + '</b><span>' + esc(x.student.sid) + ' · ' + x.count + ' 门</span></div>' +
    '<strong>' + fmtScore(x.avg) + '</strong></div>'
  ).join('');

  const risks = failList.slice(0, 8).map(x =>
    '<div class="risk-item"><div><b>' + esc(x.student.name) + '</b><span>' + esc(x.course.name) + '</span></div>' +
    '<strong>' + fmtScore(x.score) + '</strong></div>'
  ).join('');

  $('#page').innerHTML =
    '<div class="page-head"><div><h2>学情看板</h2><div class="sub">成绩、预警和课程进度集中在这里</div></div>' +
      '<button class="btn primary" id="quickEntry">录入 / 发布成绩</button></div>' +
    '<div class="stats">' +
      stat('学生总数', state.students.length + '<small> 人</small>') +
      stat('已发布课程', published + '<small>/ ' + state.courses.length + ' 门</small>') +
      stat('全班平均分', values.length ? fmtScore(average(values)) : '—') +
      stat('待关注', failList.length + '<small> 条不及格</small>') +
    '</div>' +
    '<div class="dashboard-grid">' +
      '<div class="card"><div class="card-title">成绩分布 <span>按全部已录入成绩统计</span></div>' +
        (values.length ? distributionHtml(values) : '<div class="empty">还没有成绩</div>') + '</div>' +
      '<div class="card"><div class="card-title">学霸榜 <span>学分加权平均分</span></div>' +
        (leaders || '<div class="empty">还没有成绩</div>') + '</div>' +
    '</div>' +
    '<div class="dashboard-grid">' +
      '<div class="card"><div class="card-title">课程进度 <span>点击可直接录入</span></div>' +
        (courseRows ? '<div class="table-wrap plain"><table><thead><tr><th>课程</th><th>录入</th><th>均分</th><th>及格率</th><th>状态</th><th></th></tr></thead><tbody>' +
          courseRows + '</tbody></table></div>' : '<div class="empty">先创建课程</div>') + '</div>' +
      '<div class="card"><div class="card-title">学业预警 <span>不及格成绩</span></div>' +
        (risks || '<div class="empty success-empty"><b>当前没有预警</b>所有已录入成绩均已及格</div>') + '</div>' +
    '</div>';

  $('#quickEntry').addEventListener('click', () => { state.tab = 'scores'; renderAll(); });
  $$('#page [data-course]').forEach(btn => btn.addEventListener('click', () => {
    state.currentCourse = parseInt(btn.dataset.course, 10);
    state.tab = 'scores';
    renderAll();
  }));
}

/* ---------------- 老师：成绩录入 ---------------- */

function renderTeacherScores() {
  if (!state.courses.length) {
    $('#page').innerHTML = '<div class="page-head"><div><h2>成绩录入</h2>' +
      '<div class="sub">还没有课程，先创建课程再录成绩</div></div></div>' +
      emptyCard('暂无课程', '课程需要绑定一个班级', '<button class="btn primary" id="goCourses">去创建课程</button>');
    $('#goCourses').addEventListener('click', () => { state.tab = 'courses'; renderAll(); });
    return;
  }

  if (!state.courses.some(c => c.id === state.currentCourse)) state.currentCourse = state.courses[0].id;
  const course = state.courses.find(c => c.id === state.currentCourse);
  const students = state.students.filter(s => s.class === course.class);
  const scores = state.scores.filter(g => g.course === course.id);

  const values = students.map(s => {
    const g = scores.find(x => x.sid === s.sid);
    return g ? g.score : null;
  });
  const entered = values.filter(v => v !== null);
  const avg = entered.length ? entered.reduce((a, b) => a + b, 0) / entered.length : 0;
  const max = entered.length ? Math.max.apply(null, entered) : 0;
  const passRate = entered.length ? entered.filter(v => v >= 60).length / entered.length * 100 : 0;

  const options = state.classes.map(cl => {
    const list = state.courses.filter(c => c.class === cl.code);
    if (!list.length) return '';
    return '<optgroup label="' + esc(cl.code) + '">' + list.map(c =>
      '<option value="' + c.id + '"' + (c.id === course.id ? ' selected' : '') + '>' +
      esc(c.name) + (c.published ? '（已发布）' : '（草稿）') + '</option>'
    ).join('') + '</optgroup>';
  }).join('');

  $('#page').innerHTML =
    '<div class="page-head"><div><h2>成绩录入</h2>' +
      '<div class="sub">填写成绩 → 保存 → 发布，学生端 3 秒内自动收到</div></div>' +
      '<div class="actions">' +
        '<button class="btn soft" id="saveScoresTop">保存草稿</button>' +
        (course.published
          ? '<button class="btn danger" id="withdrawScoresTop">撤回发布</button>'
          : '<button class="btn primary" id="publishScoresTop">发布成绩</button>') +
      '</div></div>' +

    '<div class="toolbar" style="margin-bottom:14px">' +
      '<select id="courseSelect" class="select">' + options + '</select>' +
      '<span class="badge blue">' + DIMENSIONS[course.dimension] + '</span>' +
      (course.published
        ? '<span class="badge green"><i class="dot"></i>已发布</span>'
        : '<span class="badge amber"><i class="dot"></i>草稿未发布</span>') +
      '<a class="btn ghost sm" href="/api/export?course_id=' + course.id + '">导出 CSV</a>' +
    '</div>' +

    '<div class="stats">' +
      stat('已录入', entered.length + '<small>/ ' + students.length + ' 人</small>') +
      stat('平均分', entered.length ? fmtScore(avg) : '—') +
      stat('最高分', entered.length ? fmtScore(max) : '—') +
      stat('及格率', entered.length ? fmtScore(passRate) + '<small>%</small>' : '—') +
    '</div>' +

    (entered.length ? '<details class="card mini-analysis"><summary>本课成绩分布与难度分析</summary>' +
      distributionHtml(entered) +
      '<p class="analysis-note">' + (avg >= 85 ? '整体掌握优秀，可以增加拓展任务。' :
        avg >= 75 ? '整体掌握良好，建议关注中低分段。' :
        avg >= 60 ? '整体基本达标，建议加强薄弱环节练习。' : '整体均分偏低，建议安排集中复习。') +
      ' 当前有 ' + entered.filter(v => v < 60).length + ' 位学生需要重点关注。</p></details>' : '') +

    '<div class="card">' +
      '<div class="toolbar" style="justify-content:space-between;margin-bottom:12px">' +
        '<span class="sub" id="saveState">修改后点“保存草稿”，再点“发布成绩”</span>' +
        '<div class="actions">' +
          '<button class="btn soft" id="saveScores">保存草稿</button>' +
          (course.published
            ? '<button class="btn danger" id="withdrawScores">撤回发布</button>'
            : '<button class="btn primary" id="publishScores">发布成绩</button>') +
        '</div>' +
      '</div>' +
      (students.length ? scoreTable(students, scores, course) : emptyCard('这个班级还没有学生', '请先到“学生管理”添加学生')) +
    '</div>';

  $('#courseSelect').addEventListener('change', e => {
    state.currentCourse = parseInt(e.target.value, 10);
    state.dirty = false;
    renderAll();
  });

  $$('#page .score-input, #page .comment-input').forEach(inp => {
    inp.addEventListener('input', () => {
      state.dirty = true;
      if (inp.classList.contains('score-input')) {
        const v = parseFloat(inp.value);
        inp.classList.toggle('warn', inp.value !== '' && (isNaN(v) || v < 0 || v > 100));
      }
      const st = $('#saveState');
      if (st) st.textContent = '有未保存的修改';
    });
  });

  const doSave = () => saveScores(course);
  const doPublish = () => confirmDialog('发布成绩', '发布后，' + course.class + ' 的学生会立即看到《' + course.name + '》的成绩。', async () => {
    /* 先把当前输入框里的成绩存起来，再发布，避免发布的是旧数据 */
    if (state.dirty && !(await saveScores(course, true))) return;
    const r = await api('/api/score/publish', { course_id: course.id, action: 'publish' });
    if (r.ok) { await loadAll(true); toast('已发布，学生端会立即收到'); }
  });
  const doWithdraw = () => confirmDialog('撤回发布', '撤回后学生将看不到《' + course.name + '》的成绩，确定撤回吗？', async () => {
    const r = await api('/api/score/publish', { course_id: course.id, action: 'withdraw' });
    if (r.ok) { await loadAll(true); toast('已撤回，学生端同步隐藏'); }
  });

  $('#saveScores').addEventListener('click', doSave);
  $('#saveScoresTop').addEventListener('click', doSave);

  if (course.published) {
    $('#withdrawScores').addEventListener('click', doWithdraw);
    $('#withdrawScoresTop').addEventListener('click', doWithdraw);
  } else {
    $('#publishScores').addEventListener('click', doPublish);
    $('#publishScoresTop').addEventListener('click', doPublish);
  }
}

function stat(k, v) {
  return '<div class="stat"><div class="k">' + esc(k) + '</div><div class="v">' + v + '</div></div>';
}

function scoreTable(students, scores, course) {
  const rows = students.map(s => {
    const g = scores.find(x => x.sid === s.sid);
    const status = g
      ? (course.published ? '<span class="badge green">已发布</span>' : '<span class="badge amber">草稿</span>')
      : '<span class="badge gray">未录入</span>';
    return '<tr>' +
      '<td class="mono">' + esc(s.sid) + '</td>' +
      '<td>' + esc(s.name) + '</td>' +
      '<td><input class="score-input" data-sid="' + esc(s.sid) + '" inputmode="decimal" ' +
        'placeholder="0-100" value="' + (g ? esc(fmtScore(g.score)) : '') + '"></td>' +
      '<td><input class="input comment-input" data-sid="' + esc(s.sid) + '" maxlength="45" ' +
        'placeholder="一句话评语" value="' + (g ? esc(g.comment || '') : '') + '"></td>' +
      '<td>' + status + '</td>' +
    '</tr>';
  }).join('');

  return '<div class="table-wrap"><table id="scoreTable">' +
    '<thead><tr><th>学号</th><th>姓名</th><th>成绩</th><th>老师评语</th><th>状态</th></tr></thead>' +
    '<tbody>' + rows + '</tbody></table></div>';
}

async function saveScores(course, quiet) {
  const inputs = $$('#page .score-input');
  const parts = [];

  for (const inp of inputs) {
    const raw = inp.value.trim();
    const commentInput = $('#page .comment-input[data-sid="' + inp.dataset.sid + '"]');
    /* | 和 ; 是本系统的简单分隔符，评语里自动换成中文符号 */
    const comment = (commentInput ? commentInput.value.trim() : '')
      .replace(/[|;]/g, '，').replace(/[\r\n]/g, ' ');
    if (raw !== '') {
      const v = parseFloat(raw);
      if (isNaN(v) || v < 0 || v > 100) {
        toast('成绩必须是 0 到 100 之间的数字');
        inp.focus();
        return false;
      }
    }
    parts.push(inp.dataset.sid + '|' + raw + '|' + comment);
  }

  const r = await api('/api/score/batch', {
    course_id: course.id,
    items: parts.join(';')
  });
  if (!r.ok) return false;

  state.dirty = false;
  await loadAll(true);
  if (!quiet) toast('成绩已保存');
  return true;
}

/* ---------------- 老师：学生管理 ---------------- */

function renderTeacherStudents() {
  const rows = state.students.map(s => {
    const search = (s.sid + ' ' + s.name + ' ' + s.class + ' ' + s.account).toLowerCase();
    return '<tr data-search="' + esc(search) + '">' +
      '<td class="mono">' + esc(s.sid) + '</td>' +
      '<td>' + esc(s.name) + '</td>' +
      '<td>' + esc(s.class) + '</td>' +
      '<td class="mono hide-sm">' + esc(s.account) + '</td>' +
      '<td class="mono hide-sm">' + esc(s.password) + '</td>' +
      '<td><div class="actions">' +
        '<button class="btn ghost sm" data-edit="' + s.id + '">编辑</button>' +
        '<button class="btn danger sm" data-del="' + s.id + '">删除</button>' +
      '</div></td>' +
    '</tr>';
  }).join('');

  $('#page').innerHTML =
    '<div class="page-head"><div><h2>学生管理</h2>' +
      '<div class="sub">共 ' + state.students.length + ' 位学生，可修改学号、班级、登录密码</div></div>' +
      '<div class="toolbar">' +
        '<input id="searchStudent" class="input search" placeholder="搜索学号 / 姓名">' +
        '<button class="btn primary" id="addStudent">新增学生</button>' +
      '</div>' +
    '</div>' +
    (state.students.length
      ? '<div class="table-wrap"><table id="studentTable"><thead><tr>' +
        '<th>学号</th><th>姓名</th><th>班级</th>' +
        '<th class="hide-sm">账号</th><th class="hide-sm">密码</th><th>操作</th>' +
        '</tr></thead><tbody>' + rows + '</tbody></table></div>'
      : emptyCard('还没有学生', '点右上角“新增学生”开始添加'));

  const search = $('#searchStudent');
  if (search) {
    search.addEventListener('input', () => {
      const q = search.value.trim().toLowerCase();
      $$('#studentTable tbody tr').forEach(tr => {
        tr.hidden = q !== '' && tr.dataset.search.indexOf(q) < 0;
      });
    });
  }

  const add = $('#addStudent');
  if (add) add.addEventListener('click', () => openStudentModal(null));

  $$('#page [data-edit]').forEach(btn => {
    btn.addEventListener('click', () => {
      const s = state.students.find(x => x.id === parseInt(btn.dataset.edit, 10));
      if (s) openStudentModal(s);
    });
  });

  $$('#page [data-del]').forEach(btn => {
    btn.addEventListener('click', () => {
      const s = state.students.find(x => x.id === parseInt(btn.dataset.del, 10));
      if (!s) return;
      confirmDialog('删除学生', '删除《' + s.name + '》后，其所有成绩也会一起删除，确定吗？', async () => {
        const r = await api('/api/student/delete', { id: s.id });
        if (r.ok) { await loadAll(true); toast('已删除'); }
      }, true);
    });
  });
}

function openStudentModal(s) {
  const isNew = !s;
  if (!state.classes.length) { toast('请先创建班级'); return; }

  openModal(isNew ? '新增学生' : '编辑学生',
    '<div class="form-grid">' +
      formItem('学号', '<input class="input" name="sid" value="' + esc(isNew ? '' : s.sid) + '" placeholder="如 326195000x5">') +
      formItem('姓名', '<input class="input" name="name" value="' + esc(isNew ? '' : s.name) + '" placeholder="学生姓名">') +
      formItem('班级', '<select class="select" name="class_code">' + classOptions(isNew ? '' : s.class) + '</select>') +
      formItem('登录账号', '<input class="input" name="account" value="' + esc(isNew ? '' : s.account) + '" placeholder="留空则等于学号">') +
      '<div class="form-item full">' +
        formItem('登录密码', '<input class="input" name="password" value="" placeholder="' +
          (isNew ? '留空默认 123456' : '留空表示不修改密码') + '">') +
      '</div>' +
    '</div>',
    async () => {
      const get = n => $('#modalBody [name="' + n + '"]').value.trim();
      const r = await api('/api/student/save', {
        id: isNew ? 0 : s.id,
        sid: get('sid'),
        name: get('name'),
        class_code: get('class_code'),
        account: get('account'),
        password: get('password')
      });
      if (!r.ok) return false;
      await loadAll(true);
      toast('已保存');
    });
}

function formItem(label, inputHtml) {
  return '<div class="form-item"><label>' + esc(label) + '</label>' + inputHtml + '</div>';
}

/* ---------------- 老师：课程管理 ---------------- */

function renderTeacherCourses() {
  const filter = state.courseFilter;
  const list = filter ? state.courses.filter(c => c.class === filter) : state.courses;

  const filterOptions = '<option value="">全部班级</option>' + state.classes.map(c =>
    '<option value="' + esc(c.code) + '"' + (c.code === filter ? ' selected' : '') + '>' + esc(c.code) + '</option>'
  ).join('');

  const cards = list.map(c => {
    const count = state.students.filter(s => s.class === c.class).length;
    const entered = state.scores.filter(g => g.course === c.id).length;
    return '<div class="card course-card">' +
      '<div class="course-top">' +
        '<div><div class="course-name">' + esc(c.name) + '</div>' +
        '<div class="course-meta">' + esc(c.class) + ' · ' + fmtScore(c.credit) + ' 学分 · ' + DIMENSIONS[c.dimension] + '</div></div>' +
        (c.published
          ? '<span class="badge green"><i class="dot"></i>已发布</span>'
          : '<span class="badge amber"><i class="dot"></i>草稿</span>') +
      '</div>' +
      '<div class="course-meta">已录入 ' + entered + ' / ' + count + ' 人' +
        (c.published && c.publishTime ? ' · ' + esc(c.publishTime) + ' 发布' : '') + '</div>' +
      '<div class="actions">' +
        '<button class="btn soft sm" data-score="' + c.id + '">录入成绩</button>' +
        '<button class="btn ghost sm" data-edit="' + c.id + '">编辑</button>' +
        '<button class="btn danger sm" data-del="' + c.id + '">删除</button>' +
      '</div>' +
    '</div>';
  }).join('');

  $('#page').innerHTML =
    '<div class="page-head"><div><h2>课程管理</h2>' +
      '<div class="sub">共 ' + state.courses.length + ' 门课程，成绩按课程发布</div></div>' +
      '<div class="toolbar">' +
        '<select id="courseFilter" class="select" style="min-width:140px">' + filterOptions + '</select>' +
        '<button class="btn primary" id="addCourse">新增课程</button>' +
      '</div>' +
    '</div>' +
    (list.length
      ? '<div class="grid-2">' + cards + '</div>'
      : emptyCard('暂无课程', state.classes.length ? '点右上角“新增课程”创建' : '请先在“班级管理”里创建班级'));

  const flt = $('#courseFilter');
  if (flt) flt.addEventListener('change', () => { state.courseFilter = flt.value; renderAll(); });
  const add = $('#addCourse');
  if (add) add.addEventListener('click', () => openCourseModal(null));

  $$('#page [data-edit]').forEach(btn => {
    btn.addEventListener('click', () => {
      const c = state.courses.find(x => x.id === parseInt(btn.dataset.edit, 10));
      if (c) openCourseModal(c);
    });
  });

  $$('#page [data-del]').forEach(btn => {
    btn.addEventListener('click', () => {
      const c = state.courses.find(x => x.id === parseInt(btn.dataset.del, 10));
      if (!c) return;
      confirmDialog('删除课程', '删除《' + c.name + '》会同时删除这门课的所有成绩，确定吗？', async () => {
        const r = await api('/api/course/delete', { id: c.id });
        if (r.ok) { await loadAll(true); toast('课程已删除'); }
      }, true);
    });
  });

  $$('#page [data-score]').forEach(btn => {
    btn.addEventListener('click', () => {
      state.currentCourse = parseInt(btn.dataset.score, 10);
      state.tab = 'scores';
      state.dirty = false;
      renderAll();
    });
  });
}

function openCourseModal(c) {
  const isNew = !c;
  if (!state.classes.length) { toast('请先创建班级'); return; }

  openModal(isNew ? '新增课程' : '编辑课程',
    '<div class="form-grid">' +
      '<div class="form-item full">' + formItem('课程名称',
        '<input class="input" name="name" value="' + esc(isNew ? '' : c.name) + '" placeholder="如 数据结构">') + '</div>' +
      formItem('所属班级', '<select class="select" name="class_code">' + classOptions(isNew ? '' : c.class) + '</select>') +
      formItem('学分', '<input class="input" name="credit" inputmode="decimal" value="' +
        esc(isNew ? '3' : fmtScore(c.credit)) + '" placeholder="如 3">') +
      '<div class="form-item full">' + formItem('六维能力归属',
        '<select class="select" name="dimension">' + DIMENSIONS.map((d, i) =>
          '<option value="' + i + '"' + (!isNew && c.dimension === i ? ' selected' : '') + '>' + d + '</option>'
        ).join('') + '</select>') + '</div>' +
    '</div>',
    async () => {
      const get = n => $('#modalBody [name="' + n + '"]').value.trim();
      const r = await api('/api/course/save', {
        id: isNew ? 0 : c.id,
        name: get('name'),
        class_code: get('class_code'),
        credit: get('credit'),
        dimension: get('dimension')
      });
      if (!r.ok) return false;
      await loadAll(true);
      toast('已保存');
    });
}

/* ---------------- 老师：班级管理 ---------------- */

function renderTeacherClasses() {
  const cards = state.classes.map(c => {
    const students = state.students.filter(s => s.class === c.code).length;
    const courses = state.courses.filter(k => k.class === c.code).length;
    return '<div class="card course-card">' +
      '<div class="course-top"><div>' +
        '<div class="course-name">' + esc(c.code) + '</div>' +
        '<div class="course-meta">' + esc(c.name) + '</div>' +
      '</div><span class="badge blue">班级</span></div>' +
      '<div class="course-meta">' + students + ' 位学生 · ' + courses + ' 门课程</div>' +
      '<div class="actions">' +
        '<button class="btn ghost sm" data-edit="' + c.id + '">编辑</button>' +
        '<button class="btn danger sm" data-del="' + c.id + '">删除</button>' +
      '</div>' +
    '</div>';
  }).join('');

  $('#page').innerHTML =
    '<div class="page-head"><div><h2>班级管理</h2>' +
      '<div class="sub">班级代号是学生和课程之间的关联键，改名会自动同步</div></div>' +
      '<button class="btn primary" id="addClass">新增班级</button>' +
    '</div>' +
    (state.classes.length
      ? '<div class="grid-2">' + cards + '</div>'
      : emptyCard('暂无班级', '先创建一个班级，例如 物联263'));

  const add = $('#addClass');
  if (add) add.addEventListener('click', () => openClassModal(null));

  $$('#page [data-edit]').forEach(btn => {
    btn.addEventListener('click', () => {
      const c = state.classes.find(x => x.id === parseInt(btn.dataset.edit, 10));
      if (c) openClassModal(c);
    });
  });

  $$('#page [data-del]').forEach(btn => {
    btn.addEventListener('click', () => {
      const c = state.classes.find(x => x.id === parseInt(btn.dataset.del, 10));
      if (!c) return;
      confirmDialog('删除班级', '确定删除班级 ' + c.code + ' 吗？有学生或课程时无法删除。', async () => {
        const r = await api('/api/class/delete', { id: c.id });
        if (r.ok) { await loadAll(true); toast('班级已删除'); }
      }, true);
    });
  });
}

function openClassModal(c) {
  const isNew = !c;
  openModal(isNew ? '新增班级' : '编辑班级',
    '<div class="form-grid">' +
      formItem('班级代号', '<input class="input" name="code" value="' + esc(isNew ? '' : c.code) + '" placeholder="如 物联263">') +
      '<div class="form-item full">' + formItem('班级名称',
        '<input class="input" name="name" value="' + esc(isNew ? '' : c.name) + '" placeholder="如 物联网工程263班">') + '</div>' +
    '</div>',
    async () => {
      const get = n => $('#modalBody [name="' + n + '"]').value.trim();
      const r = await api('/api/class/save', {
        id: isNew ? 0 : c.id,
        code: get('code'),
        name: get('name')
      });
      if (!r.ok) return false;
      await loadAll(true);
      toast('已保存');
    });
}

/* ---------------- 公告（老师可发，学生只看） ---------------- */

function renderAnnounces(editable) {
  const list = state.announces.slice().sort((a, b) => b.id - a.id).map(a =>
    '<div class="notice"><div class="notice-row">' +
      '<div><h4>' + esc(a.title) + '</h4>' +
      '<p>' + esc(a.content) + '</p>' +
      '<time>' + esc(a.time) + '</time></div>' +
      (editable ? '<button class="btn danger sm" data-del="' + a.id + '">删除</button>' : '') +
    '</div></div>'
  ).join('');

  const form = editable
    ? '<div class="card" style="margin-bottom:14px">' +
        '<div class="form-grid">' +
          '<div class="form-item full">' + formItem('公告标题',
            '<input class="input" id="annTitle" maxlength="60" placeholder="例如：期末考试安排">') + '</div>' +
          '<div class="form-item full">' + formItem('公告内容',
            '<textarea class="textarea" id="annContent" maxlength="300" placeholder="写给同学们的通知…"></textarea>') + '</div>' +
        '</div>' +
        '<div class="actions" style="justify-content:flex-end;margin-top:14px">' +
          '<button class="btn primary" id="publishAnn">发布公告</button>' +
        '</div>' +
      '</div>'
    : '';

  $('#page').innerHTML =
    '<div class="page-head"><div><h2>公告</h2>' +
      '<div class="sub">' + (editable ? '发布后所有学生都能看到' : '来自曹老师的通知') + '</div></div></div>' +
    form +
    (state.announces.length ? list : emptyCard('暂无公告', editable ? '在上方写第一条公告吧' : '老师还没有发布公告'));

  if (!editable) return;

  $('#annTitle').addEventListener('input', () => { state.dirty = true; });
  $('#annContent').addEventListener('input', () => { state.dirty = true; });

  $('#publishAnn').addEventListener('click', async () => {
    const title = $('#annTitle').value.trim();
    const content = $('#annContent').value.trim();
    if (!title) { toast('请填写公告标题'); return; }
    const r = await api('/api/announce/save', { id: 0, title, content });
    if (r.ok) {
      state.dirty = false;
      await loadAll(true);
      toast('公告已发布');
    }
  });

  $$('#page [data-del]').forEach(btn => {
    btn.addEventListener('click', () => {
      const id = parseInt(btn.dataset.del, 10);
      confirmDialog('删除公告', '删除后学生将看不到这条公告，确定吗？', async () => {
        const r = await api('/api/announce/delete', { id });
        if (r.ok) { await loadAll(true); toast('已删除'); }
      }, true);
    });
  });
}

/* ---------------- 账号设置 ---------------- */

function renderSettings() {
  const isTeacher = state.me.role === 'teacher';
  $('#page').innerHTML =
    '<div class="page-head"><div><h2>账号设置</h2>' +
      '<div class="sub">修改自己的登录密码</div></div></div>' +
    '<div class="card" style="max-width:520px">' +
      '<div class="form-grid">' +
        '<div class="form-item">' + formItem('身份', '<input class="input" disabled value="' +
          (isTeacher ? '老师' : '学生') + '">') + '</div>' +
        '<div class="form-item">' + formItem('姓名', '<input class="input" disabled value="' + esc(state.me.name) + '">') + '</div>' +
        '<div class="form-item">' + formItem('账号', '<input class="input" disabled value="' + esc(state.me.account) + '">') + '</div>' +
        '<div class="form-item">' + formItem(isTeacher ? '管理范围' : '学号',
          '<input class="input" disabled value="' + esc(isTeacher ? '全部班级' : state.me.sid) + '">') + '</div>' +
        '<div class="form-item full">' + formItem('原密码',
          '<input class="input" type="password" id="oldPwd" placeholder="请输入原密码">') + '</div>' +
        '<div class="form-item full">' + formItem('新密码',
          '<input class="input" type="password" id="newPwd" placeholder="至少 4 位">') + '</div>' +
      '</div>' +
      '<div class="actions" style="justify-content:flex-end;margin-top:16px">' +
        '<button class="btn primary" id="changePwd">修改密码</button>' +
      '</div>' +
    '</div>';

  $('#changePwd').addEventListener('click', async () => {
    const oldPwd = $('#oldPwd').value;
    const newPwd = $('#newPwd').value;
    if (!oldPwd || !newPwd) { toast('请填写原密码和新密码'); return; }
    const r = await api('/api/password', { old: oldPwd, new: newPwd });
    if (r.ok) {
      $('#oldPwd').value = '';
      $('#newPwd').value = '';
      toast('密码已修改');
    }
  });
}

/* ---------------- 学生：我的成绩 ---------------- */

function renderStudentScores() {
  const rows = state.courses.map(c => {
    const g = state.scores.find(x => x.course === c.id);
    return {
      course: c,
      score: g ? g.score : null,
      time: g ? g.updated : '',
      comment: g ? (g.comment || '') : '',
      analysis: state.analysis.find(a => a.course === c.id) || null
    };
  });

  const graded = rows.filter(r => r.score !== null);
  const totalCredit = graded.reduce((a, r) => a + r.course.credit, 0);
  const avg = totalCredit
    ? graded.reduce((a, r) => a + r.score * r.course.credit, 0) / totalCredit : 0;
  const gpa = totalCredit
    ? graded.reduce((a, r) => a + scoreGpa(r.score) * r.course.credit, 0) / totalCredit : 0;
  const passCount = graded.filter(r => r.score >= 60).length;
  const deg = Math.max(0, Math.min(100, avg)) * 3.6;
  const summary = state.summary || { rank: 0, classSize: 0, classAvg: 0 };

  const dimStats = DIMENSIONS.map((name, dim) => {
    const selected = graded.filter(r => r.course.dimension === dim);
    const stats = selected.map(r => r.analysis).filter(Boolean);
    return {
      name,
      own: selected.length ? average(selected.map(r => r.score)) : 0,
      classAvg: stats.length ? average(stats.map(a => a.avg)) : 0
    };
  }).filter(d => d.own > 0);
  const best = dimStats.slice().sort((a, b) => b.own - a.own)[0];
  const weakest = dimStats.slice().sort((a, b) => a.own - b.own)[0];

  const sorted = rows.slice().sort((a, b) => {
    if ((a.score === null) !== (b.score === null)) return a.score === null ? 1 : -1;
    return a.course.id - b.course.id;
  });

  const cards = sorted.map(r => {
    const c = r.course;
    let numHtml, meta, width = 0, fail = false, extra = '', commentHtml = '';

    if (r.score !== null) {
      const a = r.analysis;
      const diff = a ? r.score - a.avg : 0;
      fail = r.score < 60;
      numHtml = '<div class="score-result"><div class="num ' + (fail ? 'fail' : 'pass') + '">' + fmtScore(r.score) + '</div>' +
        '<span class="grade-tag">' + gradeLabel(r.score) + '</span></div>';
      meta = DIMENSIONS[c.dimension] + ' · ' + fmtScore(c.credit) + ' 学分 · ' + (r.time || '已发布');
      width = Math.max(0, Math.min(100, r.score));
      if (a) {
        extra = '<div class="compare-row">' +
          '<span>班级均分 <b>' + fmtScore(a.avg) + '</b></span>' +
          '<span class="' + (diff >= 0 ? 'up' : 'down') + '">' + (diff >= 0 ? '高于' : '低于') + '均分 ' + fmtScore(Math.abs(diff)) + '</span>' +
          (a.rank ? '<span>班级第 <b>' + a.rank + '</b> / ' + a.count + '</span>' : '') + '</div>';
      }
      if (r.comment) commentHtml = '<div class="teacher-comment"><b>曹老师评语</b>' + esc(r.comment) + '</div>';
    } else if (c.published) {
      numHtml = '<div class="num none">未录入</div>';
      meta = '已发布 · 暂无你的成绩记录';
    } else {
      numHtml = '<div class="num none">待发布</div>';
      meta = DIMENSIONS[c.dimension] + ' · 老师还未发布 · ' + fmtScore(c.credit) + ' 学分';
    }

    return '<div class="score-card rich"><div class="score-main">' +
      '<div class="info">' +
        '<div class="name">' + esc(c.name) + '</div>' +
        '<div class="meta">' + esc(meta) + '</div>' +
        '<div class="bar"><i class="' + (fail ? 'fail' : '') + '" style="width:' + width + '%"></i></div>' +
      '</div>' + numHtml + '</div>' + extra + commentHtml + '</div>';
  }).join('');

  const insight = best
    ? '<div class="insight-list">' +
      '<div><span class="insight-label good">优势能力</span><b>' + best.name + '</b><p>当前维度得分 ' + fmtScore(best.own) + '，是你最突出的能力。</p></div>' +
      '<div><span class="insight-label focus">提升重点</span><b>' + weakest.name + '</b><p>当前维度得分 ' + fmtScore(weakest.own) + '，建议优先复习相关课程。</p></div>' +
      '<div><span class="insight-label">班级对比</span><b>' + (avg >= summary.classAvg ? '高于班级平均' : '继续加油') + '</b><p>你的加权均分 ' + fmtScore(avg) + '，班级均分 ' + fmtScore(summary.classAvg) + '。</p></div>' +
      '</div>'
    : '<div class="empty">老师发布成绩后，这里会生成你的六维能力画像</div>';

  $('#page').innerHTML =
    '<div class="page-head"><div><h2>我的成绩单</h2>' +
      '<div class="sub">' + esc(state.me.class) + ' · 六维能力与班级对比</div></div>' +
      '<button class="btn ghost no-print" id="printReport">打印 / 保存 PDF</button></div>' +

    '<div class="hero report-hero">' +
      '<div class="ring" style="background:conic-gradient(#fff ' + deg + 'deg, rgba(255,255,255,.22) ' + deg + 'deg)">' +
        '<div class="ring-text"><strong>' + (graded.length ? fmtScore(avg) : '--') + '</strong><span>加权平均分</span></div>' +
      '</div>' +
      '<div class="hero-info">' +
        '<div class="hero-title"><h2>' + esc(state.me.name) + '</h2>' +
          (summary.rank === 1 ? '<span class="champion-badge">班级领跑</span>' : '') + '</div>' +
        '<p>学号 ' + esc(state.me.sid) + ' · ' + esc(state.me.class) + '</p>' +
        '<div class="hero-chips">' +
          '<div><span>班级排名</span><strong>' + (summary.rank ? summary.rank + ' / ' + summary.classSize : '—') + '</strong></div>' +
          '<div><span>GPA</span><strong>' + (graded.length ? gpa.toFixed(2) : '—') + '</strong></div>' +
          '<div><span>已修学分</span><strong>' + fmtScore(totalCredit) + '</strong></div>' +
          '<div><span>及格科目</span><strong>' + passCount + ' / ' + graded.length + '</strong></div>' +
        '</div>' +
      '</div>' +
    '</div>' +

    '<div class="analysis-grid">' +
      '<div class="card radar-card"><div class="card-title">六维能力雷达 <span>个人 vs 班级平均</span></div>' +
        radarSvg(rows) +
        '<div class="radar-legend"><span><i class="own"></i>我的能力</span><span><i class="class"></i>班级平均</span></div></div>' +
      '<div class="card"><div class="card-title">学习画像 <span>根据已发布成绩生成</span></div>' + insight + '</div>' +
    '</div>' +

    '<div class="section-title">各科成绩 <span>含班级均分、排名和老师评语</span></div>' +
    (state.courses.length ? cards : emptyCard('还没有课程', '老师创建课程后会显示在这里')) +
    '<div class="report-footer">学生成绩管理系统 · 数据由曹老师发布 · 打印时间 ' + new Date().toLocaleString() + '</div>';

  $('#printReport').addEventListener('click', () => window.print());
}

/* ---------------- 定时同步 ---------------- */

async function checkVersion() {
  if (!state.me || document.hidden) return;
  try {
    const res = await fetch('/api/version');
    if (res.status === 401) return;
    const r = await res.json();
    if (!r.ok) return;

    if (r.version !== state.version) {
      if (state.dirty) {
        $('#syncBar').hidden = false;
      } else {
        const role = state.me.role;
        await loadAll(true);
        toast(role === 'student' ? '成绩或公告已更新' : '数据已同步');
      }
    } else {
      $('#syncBar').hidden = true;
    }
  } catch (e) {
    /* 网络抖动时忽略 */
  }
}

setInterval(checkVersion, 3000);

/* ---------------- 启动 ---------------- */

(async function start() {
  try {
    const res = await fetch('/api/bootstrap');
    if (res.status === 401) return; /* 未登录，停留在登录页 */
    const r = await res.json();
    if (r.ok) {
      applyData(r);
      showApp();
    }
  } catch (e) {
    /* 服务器刚启动时忽略 */
  }
})();
