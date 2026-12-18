#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "api.h"
#include "db.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>

/*
 * api.c —— 业务接口
 * 每个 /api/xxx 对应一个小函数，前端用表单提交，后端统一返回 JSON。
 * 老师可以增删改：班级、课程、学生、成绩、公告；学生只能看自己的成绩。
 */

#define SESSION_MAX   64
#define SESSION_HOURS 12

typedef struct {
    char   token[40];
    char   role[12];   /* teacher / student */
    char   account[40];
    time_t last;
} Session;

static Session g_sessions[SESSION_MAX];

/* 拼 JSON 用的大缓冲区（单线程，够用即可） */
static char g_out[1024 * 1024];
static int  g_out_len;

/* ---------- JSON 输出小工具 ---------- */

static void j_reset(void)
{
    g_out_len = 0;
    g_out[0] = '\0';
}

static void j_add(const char *fmt, ...)
{
    va_list ap;
    int room = (int)sizeof(g_out) - g_out_len - 1;
    int n;

    if (room <= 0) return;
    va_start(ap, fmt);
    n = vsnprintf(g_out + g_out_len, room, fmt, ap);
    va_end(ap);
    if (n > 0) g_out_len += (n < room ? n : room);
}

static void j_str(const char *s)
{
    char esc[8192];
    json_escape(s ? s : "", esc, sizeof(esc));
    j_add("\"%s\"", esc);
}

static void send_json(int fd, int status)
{
    http_respond(fd, status, "application/json; charset=utf-8", g_out, g_out_len, NULL);
}

static void send_ok(int fd)
{
    j_reset();
    j_add("{\"ok\":true,\"version\":%d}", db_version());
    send_json(fd, 200);
}

static void send_fail(int fd, int status, const char *msg)
{
    j_reset();
    j_add("{\"ok\":false,\"msg\":");
    j_str(msg);
    j_add("}");
    send_json(fd, status);
}

static void j_class(const ClassInfo *c)
{
    j_add("{\"id\":%d,\"code\":", c->id);
    j_str(c->code);
    j_add(",\"name\":");
    j_str(c->name);
    j_add("}");
}

static void j_course(const Course *k)
{
    j_add("{\"id\":%d,\"name\":", k->id);
    j_str(k->name);
    j_add(",\"class\":");
    j_str(k->class_code);
    j_add(",\"credit\":%.1f,\"dimension\":%d,\"published\":%d,\"publishTime\":",
          k->credit, k->dimension, k->published);
    j_str(k->publish_time);
    j_add("}");
}

static void j_student(const Student *s, int with_password)
{
    j_add("{\"id\":%d,\"sid\":", s->id);
    j_str(s->sid);
    j_add(",\"name\":");
    j_str(s->name);
    j_add(",\"class\":");
    j_str(s->class_code);
    j_add(",\"account\":");
    j_str(s->account);
    if (with_password) {
        j_add(",\"password\":");
        j_str(s->password);
    }
    j_add("}");
}

static void j_score(const Score *g)
{
    j_add("{\"course\":%d,\"sid\":", g->course_id);
    j_str(g->sid);
    j_add(",\"score\":%.1f,\"published\":%d,\"updated\":", g->score, g->published);
    j_str(g->updated);
    j_add(",\"comment\":");
    j_str(g->comment);
    j_add("}");
}

static void j_announce(const Announce *a)
{
    j_add("{\"id\":%d,\"title\":", a->id);
    j_str(a->title);
    j_add(",\"content\":");
    j_str(a->content);
    j_add(",\"time\":");
    j_str(a->time);
    j_add("}");
}

/* ---------- 会话 ---------- */

static Session *session_get(const char *token)
{
    int i;
    time_t now = time(NULL);

    if (!token || !token[0]) return NULL;
    for (i = 0; i < SESSION_MAX; i++) {
        if (g_sessions[i].token[0] &&
            strcmp(g_sessions[i].token, token) == 0 &&
            now - g_sessions[i].last < SESSION_HOURS * 3600) {
            g_sessions[i].last = now;
            return &g_sessions[i];
        }
    }
    return NULL;
}

static Session *session_create(const char *role, const char *account)
{
    int i, slot = -1;
    time_t now = time(NULL);

    for (i = 0; i < SESSION_MAX; i++) {
        int expired = (g_sessions[i].token[0] == '\0') ||
                      (now - g_sessions[i].last >= SESSION_HOURS * 3600);
        if (expired) { slot = i; break; }
    }
    if (slot < 0) slot = 0; /* 会话满了就复用第一个 */

    memset(&g_sessions[slot], 0, sizeof(Session));
    snprintf(g_sessions[slot].token, sizeof(g_sessions[slot].token),
             "%08lx%08lx", (unsigned long)rand(), (unsigned long)time(NULL));
    strncpy(g_sessions[slot].role, role, sizeof(g_sessions[slot].role) - 1);
    strncpy(g_sessions[slot].account, account, sizeof(g_sessions[slot].account) - 1);
    g_sessions[slot].last = now;
    return &g_sessions[slot];
}

static void session_destroy(const char *token)
{
    int i;
    if (!token) return;
    for (i = 0; i < SESSION_MAX; i++)
        if (strcmp(g_sessions[i].token, token) == 0)
            g_sessions[i].token[0] = '\0';
}

/* 取出登录状态；没登录会直接回 401 */
static Session *require_login(int fd, HttpRequest *req)
{
    Session *s = session_get(req->sid);
    if (!s) send_fail(fd, 401, "请先登录");
    return s;
}

static Session *require_teacher(int fd, HttpRequest *req)
{
    Session *s = require_login(fd, req);
    if (!s) return NULL;
    if (strcmp(s->role, "teacher") != 0) {
        send_fail(fd, 403, "只有老师可以进行此操作");
        return NULL;
    }
    return s;
}

/* ---------- 表单小工具 ---------- */

static char *trim(char *s)
{
    char *end;
    while (*s == ' ' || *s == '\t') s++;
    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' ||
                       end[-1] == '\r' || end[-1] == '\n'))
        *--end = '\0';
    return s;
}

/* 取字段并去掉首尾空白；返回指针指向 out */
static char *field(HttpRequest *req, const char *key, char *out, int cap)
{
    out[0] = '\0';
    form_get(req->body, key, out, cap);
    return trim(out);
}

/* 只用于 int 参数，缺省返回 0 */
static int field_int(HttpRequest *req, const char *key)
{
    char buf[32];
    buf[0] = '\0';
    form_get(req->body, key, buf, sizeof(buf));
    return atoi(buf);
}

/* ---------- 登录 / 登出 ---------- */

static void api_login(int fd, HttpRequest *req)
{
    char role[16], account[40], password[40];
    char cookie[160];
    Session *s;

    field(req, "role", role, sizeof(role));
    field(req, "account", account, sizeof(account));
    field(req, "password", password, sizeof(password));

    if (!account[0]) { send_fail(fd, 200, "请输入账号"); return; }

    if (strcmp(role, "teacher") == 0) {
        if (strcmp(account, g_teacher.account) != 0 ||
            strcmp(password, g_teacher.password) != 0) {
            send_fail(fd, 200, "老师账号或密码错误");
            return;
        }
        s = session_create("teacher", account);
    } else {
        Student *st = db_find_student_by_account(account);
        if (!st || strcmp(password, st->password) != 0) {
            send_fail(fd, 200, "学号或密码错误");
            return;
        }
        s = session_create("student", account);
    }

    snprintf(cookie, sizeof(cookie),
             "Set-Cookie: sid=%s; Path=/; HttpOnly; SameSite=Lax\r\n", s->token);

    j_reset();
    j_add("{\"ok\":true,\"version\":%d,\"me\":{\"role\":", db_version());
    if (strcmp(s->role, "teacher") == 0) {
        j_add("\"teacher\",\"name\":");
        j_str(g_teacher.name);
        j_add(",\"account\":");
        j_str(g_teacher.account);
    } else {
        Student *st = db_find_student_by_account(account);
        j_add("\"student\",\"name\":");
        j_str(st->name);
        j_add(",\"account\":");
        j_str(st->account);
        j_add(",\"sid\":");
        j_str(st->sid);
        j_add(",\"class\":");
        j_str(st->class_code);
    }
    j_add("}}");
    http_respond(fd, 200, "application/json; charset=utf-8", g_out, g_out_len, cookie);
}

static void api_logout(int fd, HttpRequest *req)
{
    session_destroy(req->sid);
    http_respond(fd, 200, "application/json; charset=utf-8",
                 "{\"ok\":true}", 11,
                 "Set-Cookie: sid=; Path=/; Max-Age=0\r\n");
}

/* ---------- 一次性拉取全部数据 ---------- */

static void api_bootstrap(int fd, HttpRequest *req)
{
    Session *s = require_login(fd, req);
    int i;

    if (!s) return;

    j_reset();
    j_add("{\"ok\":true,\"version\":%d,\"me\":{\"role\":", db_version());

    if (strcmp(s->role, "teacher") == 0) {
        j_add("\"teacher\",\"name\":");
        j_str(g_teacher.name);
        j_add(",\"account\":");
        j_str(g_teacher.account);
        j_add("},\"classes\":[");
        for (i = 0; i < g_class_count; i++) {
            if (i) j_add(",");
            j_class(&g_classes[i]);
        }
        j_add("],\"courses\":[");
        for (i = 0; i < g_course_count; i++) {
            if (i) j_add(",");
            j_course(&g_courses[i]);
        }
        j_add("],\"students\":[");
        for (i = 0; i < g_student_count; i++) {
            if (i) j_add(",");
            j_student(&g_students[i], 1);
        }
        j_add("],\"scores\":[");
        for (i = 0; i < g_score_count; i++) {
            if (i) j_add(",");
            j_score(&g_scores[i]);
        }
        j_add("],\"announces\":[");
        for (i = 0; i < g_announce_count; i++) {
            if (i) j_add(",");
            j_announce(&g_announces[i]);
        }
        j_add("]}");
    } else {
        Student *st = db_find_student_by_account(s->account);
        if (!st) { send_fail(fd, 401, "账号不存在"); return; }

        j_add("\"student\",\"name\":");
        j_str(st->name);
        j_add(",\"account\":");
        j_str(st->account);
        j_add(",\"sid\":");
        j_str(st->sid);
        j_add(",\"class\":");
        j_str(st->class_code);
        j_add("},\"classes\":[],\"courses\":[");
        {
            int first = 1;
            for (i = 0; i < g_course_count; i++) {
                if (strcmp(g_courses[i].class_code, st->class_code) != 0) continue;
                if (!first) j_add(",");
                first = 0;
                j_course(&g_courses[i]);
            }
        }
        j_add("],\"students\":[");
        j_student(st, 0);
        j_add("],\"scores\":[");
        {
            int first = 1;
            for (i = 0; i < g_score_count; i++) {
                Course *k;
                if (strcmp(g_scores[i].sid, st->sid) != 0) continue;
                if (!g_scores[i].published) continue;
                k = db_find_course(g_scores[i].course_id);
                if (!k || !k->published) continue;
                if (!first) j_add(",");
                first = 0;
                j_score(&g_scores[i]);
            }
        }

        /* 学情分析：只给班级统计和自己的名次，不暴露其他学生分数 */
        j_add("],\"analysis\":[");
        {
            int first = 1, ci;
            for (ci = 0; ci < g_course_count; ci++) {
                Course *k = &g_courses[ci];
                Score *own;
                double sum = 0, max = 0, min = 100;
                int count = 0, rank = 0, si;

                if (strcmp(k->class_code, st->class_code) != 0 || !k->published) continue;
                own = db_find_score(k->id, st->sid);

                for (si = 0; si < g_score_count; si++) {
                    Score *g = &g_scores[si];
                    Student *other;
                    if (g->course_id != k->id || !g->published) continue;
                    other = db_find_student_by_sid(g->sid);
                    if (!other || strcmp(other->class_code, k->class_code) != 0) continue;
                    sum += g->score;
                    if (g->score > max) max = g->score;
                    if (g->score < min) min = g->score;
                    count++;
                    if (own && g->score > own->score) rank++;
                }
                if (own && own->published) rank++;
                if (!first) j_add(",");
                first = 0;
                j_add("{\"course\":%d,\"avg\":%.1f,\"count\":%d,\"rank\":%d,\"max\":%.1f,\"min\":%.1f}",
                      k->id, count ? sum / count : 0, count, rank, count ? max : 0, count ? min : 0);
            }
        }

        /* 总排名：按已发布课程的学分加权平均分计算 */
        j_add("],\"summary\":");
        {
            double own_avg = 0, class_sum = 0;
            int class_size = 0, graded = 0, rank = 1, si, ci, own_has_score = 0;

            for (si = 0; si < g_student_count; si++) {
                Student *other = &g_students[si];
                double sum = 0, credit = 0, avg;
                if (strcmp(other->class_code, st->class_code) != 0) continue;
                class_size++;
                for (ci = 0; ci < g_course_count; ci++) {
                    Course *k = &g_courses[ci];
                    Score *g;
                    if (!k->published || strcmp(k->class_code, st->class_code) != 0) continue;
                    g = db_find_score(k->id, other->sid);
                    if (!g || !g->published) continue;
                    sum += g->score * k->credit;
                    credit += k->credit;
                }
                if (credit <= 0) continue;
                avg = sum / credit;
                graded++;
                class_sum += avg;
                if (strcmp(other->sid, st->sid) == 0) {
                    own_avg = avg;
                    own_has_score = 1;
                }
            }

            for (si = 0; si < g_student_count; si++) {
                Student *other = &g_students[si];
                double sum = 0, credit = 0;
                if (strcmp(other->class_code, st->class_code) != 0 ||
                    strcmp(other->sid, st->sid) == 0) continue;
                for (ci = 0; ci < g_course_count; ci++) {
                    Course *k = &g_courses[ci];
                    Score *g;
                    if (!k->published || strcmp(k->class_code, st->class_code) != 0) continue;
                    g = db_find_score(k->id, other->sid);
                    if (!g || !g->published) continue;
                    sum += g->score * k->credit;
                    credit += k->credit;
                }
                if (credit > 0 && sum / credit > own_avg) rank++;
            }
            j_add("{\"rank\":%d,\"classSize\":%d,\"gradedStudents\":%d,\"classAvg\":%.1f}",
                  own_has_score ? rank : 0, class_size, graded,
                  graded ? class_sum / graded : 0);
        }
        j_add(",\"announces\":[");
        for (i = 0; i < g_announce_count; i++) {
            if (i) j_add(",");
            j_announce(&g_announces[i]);
        }
        j_add("]}");
    }

    send_json(fd, 200);
}

/* ---------- 班级 ---------- */

static void api_class_save(int fd, HttpRequest *req)
{
    char code[32], name[48];
    char old_code[32];
    int id, i;

    if (!require_teacher(fd, req)) return;

    id = field_int(req, "id");
    field(req, "code", code, sizeof(code));
    field(req, "name", name, sizeof(name));

    if (!code[0] || !name[0]) { send_fail(fd, 200, "班级代号和名称都要填写"); return; }

    old_code[0] = '\0';
    if (id == 0) {
        if (g_class_count >= MAX_CLASSES) { send_fail(fd, 200, "班级数量已达上限"); return; }
        if (db_find_class(code)) { send_fail(fd, 200, "班级代号已存在"); return; }
        {
            ClassInfo *c = &g_classes[g_class_count];
            memset(c, 0, sizeof(*c));
            c->id = db_next_class_id();
            strcpy(c->code, code);
            strcpy(c->name, name);
            g_class_count++;
        }
    } else {
        ClassInfo *c = NULL;
        for (i = 0; i < g_class_count; i++)
            if (g_classes[i].id == id) { c = &g_classes[i]; break; }
        if (!c) { send_fail(fd, 200, "班级不存在"); return; }

        for (i = 0; i < g_class_count; i++) {
            if (g_classes[i].id != id && strcmp(g_classes[i].code, code) == 0) {
                send_fail(fd, 200, "班级代号已存在");
                return;
            }
        }
        strcpy(old_code, c->code);
        strcpy(c->code, code);
        strcpy(c->name, name);

        /* 班级代号改了，课程和学生里的引用一起改，保证数据一致 */
        if (strcmp(old_code, code) != 0) {
            for (i = 0; i < g_course_count; i++)
                if (strcmp(g_courses[i].class_code, old_code) == 0)
                    strcpy(g_courses[i].class_code, code);
            for (i = 0; i < g_student_count; i++)
                if (strcmp(g_students[i].class_code, old_code) == 0)
                    strcpy(g_students[i].class_code, code);
        }
    }

    db_bump();
    send_ok(fd);
}

static void api_class_delete(int fd, HttpRequest *req)
{
    int id = field_int(req, "id");
    int i, idx = -1;
    char code[32];

    if (!require_teacher(fd, req)) return;

    for (i = 0; i < g_class_count; i++)
        if (g_classes[i].id == id) { idx = i; break; }
    if (idx < 0) { send_fail(fd, 200, "班级不存在"); return; }

    strcpy(code, g_classes[idx].code);
    for (i = 0; i < g_student_count; i++)
        if (strcmp(g_students[i].class_code, code) == 0) {
            send_fail(fd, 200, "该班级还有学生，请先删除或转移学生");
            return;
        }
    for (i = 0; i < g_course_count; i++)
        if (strcmp(g_courses[i].class_code, code) == 0) {
            send_fail(fd, 200, "该班级还有课程，请先删除课程");
            return;
        }

    for (i = idx; i < g_class_count - 1; i++)
        g_classes[i] = g_classes[i + 1];
    g_class_count--;
    db_bump();
    send_ok(fd);
}

/* ---------- 课程 ---------- */

static void api_course_save(int fd, HttpRequest *req)
{
    char name[64], class_code[32], credit_buf[16];
    int id, i, dimension;
    double credit;

    if (!require_teacher(fd, req)) return;

    id = field_int(req, "id");
    field(req, "name", name, sizeof(name));
    field(req, "class_code", class_code, sizeof(class_code));
    field(req, "credit", credit_buf, sizeof(credit_buf));
    dimension = field_int(req, "dimension");
    if (dimension < 0 || dimension > 5) dimension = 0;

    if (!name[0]) { send_fail(fd, 200, "请填写课程名称"); return; }
    if (!class_code[0] || !db_find_class(class_code)) {
        send_fail(fd, 200, "请选择正确的班级");
        return;
    }

    credit = atof(credit_buf);
    if (credit <= 0 || credit > 20) credit = 2.0;

    if (id == 0) {
        Course *k;
        if (g_course_count >= MAX_COURSES) { send_fail(fd, 200, "课程数量已达上限"); return; }
        k = &g_courses[g_course_count];
        memset(k, 0, sizeof(*k));
        k->id = db_next_course_id();
        strcpy(k->name, name);
        strcpy(k->class_code, class_code);
        k->credit = credit;
        k->dimension = dimension;
        k->published = 0;
        g_course_count++;
    } else {
        Course *k = NULL;
        char old_class[32];
        for (i = 0; i < g_course_count; i++)
            if (g_courses[i].id == id) { k = &g_courses[i]; break; }
        if (!k) { send_fail(fd, 200, "课程不存在"); return; }

        strcpy(old_class, k->class_code);
        strcpy(k->name, name);
        strcpy(k->class_code, class_code);
        k->credit = credit;
        k->dimension = dimension;

        /* 课程换班级后，旧班级学生的成绩不再属于这门课，清掉以免错乱 */
        if (strcmp(old_class, class_code) != 0) {
            for (i = g_score_count - 1; i >= 0; i--)
                if (g_scores[i].course_id == id) {
                    int j;
                    for (j = i; j < g_score_count - 1; j++)
                        g_scores[j] = g_scores[j + 1];
                    g_score_count--;
                }
            k->published = 0;
            k->publish_time[0] = '\0';
        }
    }

    db_bump();
    send_ok(fd);
}

static void api_course_delete(int fd, HttpRequest *req)
{
    int id = field_int(req, "id");
    int i, idx = -1;

    if (!require_teacher(fd, req)) return;

    for (i = 0; i < g_course_count; i++)
        if (g_courses[i].id == id) { idx = i; break; }
    if (idx < 0) { send_fail(fd, 200, "课程不存在"); return; }

    /* 删除课程时一并删除这门课的成绩 */
    for (i = g_score_count - 1; i >= 0; i--)
        if (g_scores[i].course_id == id) {
            int j;
            for (j = i; j < g_score_count - 1; j++)
                g_scores[j] = g_scores[j + 1];
            g_score_count--;
        }

    for (i = idx; i < g_course_count - 1; i++)
        g_courses[i] = g_courses[i + 1];
    g_course_count--;
    db_bump();
    send_ok(fd);
}

/* ---------- 学生 ---------- */

static void api_student_save(int fd, HttpRequest *req)
{
    char sid[32], name[32], class_code[32], account[40], password[40];
    int id, i;

    if (!require_teacher(fd, req)) return;

    id = field_int(req, "id");
    field(req, "sid", sid, sizeof(sid));
    field(req, "name", name, sizeof(name));
    field(req, "class_code", class_code, sizeof(class_code));
    field(req, "account", account, sizeof(account));
    field(req, "password", password, sizeof(password));

    if (!sid[0] || !name[0]) { send_fail(fd, 200, "学号和姓名都要填写"); return; }
    if (password[0] && strlen(password) < 4) {
        send_fail(fd, 200, "密码至少 4 位");
        return;
    }
    if (!class_code[0] || !db_find_class(class_code)) {
        send_fail(fd, 200, "请选择正确的班级");
        return;
    }
    if (!account[0]) strcpy(account, sid);

    for (i = 0; i < g_student_count; i++) {
        if (g_students[i].id == id) continue;
        if (strcmp(g_students[i].sid, sid) == 0) { send_fail(fd, 200, "学号已存在"); return; }
        if (strcmp(g_students[i].account, account) == 0) { send_fail(fd, 200, "登录账号已存在"); return; }
    }

    if (id == 0) {
        Student *st;
        if (g_student_count >= MAX_STUDENTS) { send_fail(fd, 200, "学生数量已达上限"); return; }
        st = &g_students[g_student_count];
        memset(st, 0, sizeof(*st));
        st->id = db_next_student_id();
        strcpy(st->sid, sid);
        strcpy(st->name, name);
        strcpy(st->class_code, class_code);
        strcpy(st->account, account);
        strcpy(st->password, password[0] ? password : "123456");
        g_student_count++;
    } else {
        Student *st = db_find_student_by_id(id);
        char old_sid[32];
        if (!st) { send_fail(fd, 200, "学生不存在"); return; }

        strcpy(old_sid, st->sid);
        strcpy(st->sid, sid);
        strcpy(st->name, name);
        strcpy(st->class_code, class_code);
        strcpy(st->account, account);
        if (password[0]) strcpy(st->password, password); /* 留空表示不改密码 */

        /* 学号改了，把已有成绩一起迁过去，避免成绩丢失 */
        if (strcmp(old_sid, sid) != 0) {
            for (i = 0; i < g_score_count; i++)
                if (strcmp(g_scores[i].sid, old_sid) == 0)
                    strcpy(g_scores[i].sid, sid);
        }
    }

    db_bump();
    send_ok(fd);
}

static void api_student_delete(int fd, HttpRequest *req)
{
    int id = field_int(req, "id");
    int i, idx = -1;
    char sid[32];

    if (!require_teacher(fd, req)) return;

    for (i = 0; i < g_student_count; i++)
        if (g_students[i].id == id) { idx = i; break; }
    if (idx < 0) { send_fail(fd, 200, "学生不存在"); return; }

    strcpy(sid, g_students[idx].sid);
    for (i = g_score_count - 1; i >= 0; i--)
        if (strcmp(g_scores[i].sid, sid) == 0) {
            int j;
            for (j = i; j < g_score_count - 1; j++)
                g_scores[j] = g_scores[j + 1];
            g_score_count--;
        }

    for (i = idx; i < g_student_count - 1; i++)
        g_students[i] = g_students[i + 1];
    g_student_count--;
    db_bump();
    send_ok(fd);
}

/* ---------- 成绩 ---------- */

/* 批量保存：items = "学号|成绩|评语;学号|成绩|评语"，成绩留空表示删除 */
static void api_score_batch(int fd, HttpRequest *req)
{
    char items[32768];
    int course_id = field_int(req, "course_id");
    Course *k;
    char *p;
    int changed = 0;
    char t[24];

    if (!require_teacher(fd, req)) return;

    k = db_find_course(course_id);
    if (!k) { send_fail(fd, 200, "课程不存在"); return; }

    field(req, "items", items, sizeof(items));
    now_str(t, sizeof(t));

    p = items;
    while (*p) {
        char *semi = strchr(p, ';');
        char *bar;
        char *bar2;
        char *sid;
        char *score_str;
        char comment[160];
        Score *g;
        int idx = -1, i;

        if (semi) *semi++ = '\0';
        comment[0] = '\0';
        bar = strchr(p, '|');
        if (bar) {
            *bar = '\0';
            sid = trim(p);
            bar2 = strchr(bar + 1, '|');
            if (bar2) {
                *bar2 = '\0';
                strncpy(comment, trim(bar2 + 1), sizeof(comment) - 1);
                comment[sizeof(comment) - 1] = '\0';
            }
            score_str = trim(bar + 1);
        } else {
            sid = trim(p);
            score_str = (char *)"";
        }

        if (sid[0] && strlen(sid) < sizeof(g_scores[0].sid)) {
            g = db_find_score(course_id, sid);
            for (i = 0; i < g_score_count; i++)
                if (&g_scores[i] == g) { idx = i; break; }

            if (!score_str[0]) {
                if (idx >= 0) {
                    for (i = idx; i < g_score_count - 1; i++)
                        g_scores[i] = g_scores[i + 1];
                    g_score_count--;
                    changed = 1;
                }
            } else {
                double v = atof(score_str);
                if (v < 0) v = 0;
                if (v > 100) v = 100;
                if (idx < 0) {
                    if (g_score_count >= MAX_SCORES) {
                        if (!semi) break;
                        p = semi;
                        continue;
                    }
                    g = &g_scores[g_score_count++];
                    memset(g, 0, sizeof(*g));
                    g->course_id = course_id;
                    strcpy(g->sid, sid);
                }
                g->score = v;
                g->published = k->published;
                strcpy(g->updated, t);
                strcpy(g->comment, comment);
                changed = 1;
            }
        }
        if (!semi) break;
        p = semi;
    }

    if (changed) db_bump();
    send_ok(fd);
}

/* 发布 / 撤回：action=publish|withdraw */
static void api_score_publish(int fd, HttpRequest *req)
{
    char action[16], t[24];
    int course_id = field_int(req, "course_id");
    Course *k;
    int i;

    if (!require_teacher(fd, req)) return;

    k = db_find_course(course_id);
    if (!k) { send_fail(fd, 200, "课程不存在"); return; }

    field(req, "action", action, sizeof(action));
    now_str(t, sizeof(t));

    if (strcmp(action, "withdraw") == 0) {
        k->published = 0;
        k->publish_time[0] = '\0';
        for (i = 0; i < g_score_count; i++)
            if (g_scores[i].course_id == course_id) g_scores[i].published = 0;
    } else {
        int count = 0;
        for (i = 0; i < g_score_count; i++)
            if (g_scores[i].course_id == course_id) count++;
        if (count == 0) {
            send_fail(fd, 200, "这门课还没有任何成绩，先录入再发布");
            return;
        }
        k->published = 1;
        strcpy(k->publish_time, t);
        for (i = 0; i < g_score_count; i++)
            if (g_scores[i].course_id == course_id) g_scores[i].published = 1;
    }

    db_bump();
    send_ok(fd);
}

/* ---------- 公告 ---------- */

static void api_announce_save(int fd, HttpRequest *req)
{
    char title[64], content[512], t[24];
    int id, i;

    if (!require_teacher(fd, req)) return;

    id = field_int(req, "id");
    field(req, "title", title, sizeof(title));
    field(req, "content", content, sizeof(content));

    if (!title[0]) { send_fail(fd, 200, "请填写公告标题"); return; }

    now_str(t, sizeof(t));

    if (id == 0) {
        Announce *a;
        if (g_announce_count >= MAX_ANNOUNCES) {
            send_fail(fd, 200, "公告数量已达上限，请先删除旧公告");
            return;
        }
        a = &g_announces[g_announce_count];
        memset(a, 0, sizeof(*a));
        a->id = db_next_announce_id();
        strcpy(a->title, title);
        strcpy(a->content, content);
        strcpy(a->time, t);
        g_announce_count++;
    } else {
        Announce *a = NULL;
        for (i = 0; i < g_announce_count; i++)
            if (g_announces[i].id == id) { a = &g_announces[i]; break; }
        if (!a) { send_fail(fd, 200, "公告不存在"); return; }
        strcpy(a->title, title);
        strcpy(a->content, content);
        strcpy(a->time, t);
    }

    db_bump();
    send_ok(fd);
}

static void api_announce_delete(int fd, HttpRequest *req)
{
    int id = field_int(req, "id");
    int i, idx = -1;

    if (!require_teacher(fd, req)) return;

    for (i = 0; i < g_announce_count; i++)
        if (g_announces[i].id == id) { idx = i; break; }
    if (idx < 0) { send_fail(fd, 200, "公告不存在"); return; }

    for (i = idx; i < g_announce_count - 1; i++)
        g_announces[i] = g_announces[i + 1];
    g_announce_count--;
    db_bump();
    send_ok(fd);
}

/* ---------- 修改密码 ---------- */

static void api_password(int fd, HttpRequest *req)
{
    char old_pwd[40], new_pwd[40];
    Session *s = require_login(fd, req);

    if (!s) return;

    field(req, "old", old_pwd, sizeof(old_pwd));
    field(req, "new", new_pwd, sizeof(new_pwd));

    if (strlen(new_pwd) < 4) { send_fail(fd, 200, "新密码至少 4 位"); return; }

    if (strcmp(s->role, "teacher") == 0) {
        if (strcmp(old_pwd, g_teacher.password) != 0) {
            send_fail(fd, 200, "原密码不正确");
            return;
        }
        strcpy(g_teacher.password, new_pwd);
    } else {
        Student *st = db_find_student_by_account(s->account);
        if (!st) { send_fail(fd, 401, "账号不存在"); return; }
        if (strcmp(old_pwd, st->password) != 0) {
            send_fail(fd, 200, "原密码不正确");
            return;
        }
        strcpy(st->password, new_pwd);
    }

    db_bump();
    send_ok(fd);
}

/* ---------- 导出成绩 CSV ---------- */

static char g_csv[512 * 1024];

static void api_export(int fd, HttpRequest *req)
{
    char idbuf[32];
    int course_id;
    Course *k;
    int i, len = 0;

    if (!require_teacher(fd, req)) return;

    form_get(req->query, "course_id", idbuf, sizeof(idbuf));
    course_id = atoi(idbuf);
    k = db_find_course(course_id);
    if (!k) { send_fail(fd, 200, "课程不存在"); return; }

    len += sprintf(g_csv + len, "\xEF\xBB\xBF学号,姓名,成绩,状态\n");
    for (i = 0; i < g_student_count; i++) {
        Score *g;
        if (strcmp(g_students[i].class_code, k->class_code) != 0) continue;
        g = db_find_score(course_id, g_students[i].sid);
        if (g) {
            len += sprintf(g_csv + len, "%s,%s,%.1f,%s\n",
                           g_students[i].sid, g_students[i].name, g->score,
                           g->published ? "已发布" : "草稿");
        } else {
            len += sprintf(g_csv + len, "%s,%s,,未录入\n",
                           g_students[i].sid, g_students[i].name);
        }
    }

    http_respond(fd, 200, "text/csv; charset=utf-8", g_csv, len,
                 "Content-Disposition: attachment; filename=grades.csv\r\n");
}

/* ---------- 路由 ---------- */

int api_handle(int fd, HttpRequest *req)
{
    if (strncmp(req->path, "/api/", 5) != 0) return 0;

    if (strcmp(req->path, "/api/login") == 0) {
        api_login(fd, req);
    } else if (strcmp(req->path, "/api/logout") == 0) {
        api_logout(fd, req);
    } else if (strcmp(req->path, "/api/version") == 0) {
        send_ok(fd);
    } else if (strcmp(req->path, "/api/bootstrap") == 0) {
        api_bootstrap(fd, req);
    } else if (strcmp(req->path, "/api/class/save") == 0) {
        api_class_save(fd, req);
    } else if (strcmp(req->path, "/api/class/delete") == 0) {
        api_class_delete(fd, req);
    } else if (strcmp(req->path, "/api/course/save") == 0) {
        api_course_save(fd, req);
    } else if (strcmp(req->path, "/api/course/delete") == 0) {
        api_course_delete(fd, req);
    } else if (strcmp(req->path, "/api/student/save") == 0) {
        api_student_save(fd, req);
    } else if (strcmp(req->path, "/api/student/delete") == 0) {
        api_student_delete(fd, req);
    } else if (strcmp(req->path, "/api/score/batch") == 0) {
        api_score_batch(fd, req);
    } else if (strcmp(req->path, "/api/score/publish") == 0) {
        api_score_publish(fd, req);
    } else if (strcmp(req->path, "/api/announce/save") == 0) {
        api_announce_save(fd, req);
    } else if (strcmp(req->path, "/api/announce/delete") == 0) {
        api_announce_delete(fd, req);
    } else if (strcmp(req->path, "/api/password") == 0) {
        api_password(fd, req);
    } else if (strcmp(req->path, "/api/export") == 0) {
        api_export(fd, req);
    } else {
        send_fail(fd, 404, "接口不存在");
    }
    return 1;
}
