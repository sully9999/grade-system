﻿/*
 * =====================================================================
 *  学生成绩管理系统 · 单文件完整版（C 语言）
 * ---------------------------------------------------------------------
 *  编译： gcc grade_system_single.c -o grade_system_single.exe -lws2_32
 *     或： zig cc -O2 grade_system_single.c -o grade_system_single.exe -lws2_32
 *     或： 直接把这个文件拖进 Dev-C++ / Visual Studio 编译运行
 *
 *  运行： 双击 exe（或命令行 grade_system_single.exe 8081）
 *         会自动打开浏览器 http://127.0.0.1:8080
 *
 *  账号： 老师 cao / 123456
 *         学生 326195000x1 ~ 326195000x4 / 123456
 *
 *  说明： 网页（HTML/CSS/JS）已经全部内嵌在本文件末尾的字符串里，
 *         不需要 web 目录；数据会保存在 exe 同目录的 data/db.txt。
 * =====================================================================
 */
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <stddef.h>

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #include <windows.h>
  #include <direct.h>
  #define CLOSE_SOCKET closesocket
#else
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <arpa/inet.h>
  #include <unistd.h>
  #include <sys/stat.h>
  #define CLOSE_SOCKET close
#endif

/* ==================== 一、协议层声明（原 http.h） ==================== */
#ifndef HTTP_H
#define HTTP_H

/*
 * http.h —— HTTP 协议小工具
 * 负责：接收一个浏览器请求、解析表单、返回响应、URL 解码、JSON 转义。
 * 这里不涉及业务，任何业务模块都可以复用。
 */

#define HTTP_MAX_BODY (256 * 1024) /* 请求体最大 256KB，足够本系统使用 */

typedef struct {
    char method[8];      /* GET / POST */
    char path[256];      /* 例如 /api/login （不含 ? 后面的参数） */
    char query[512];     /* ? 后面的参数 */
    char body[HTTP_MAX_BODY]; /* POST 的正文（表单数据） */
    int  body_len;
    char sid[64];        /* Cookie 里的会话编号 */
} HttpRequest;

/* 从 socket 读取并解析一个完整请求，成功返回 1，连接断开返回 0 */
int  http_recv_request(int fd, HttpRequest *req);

/* 发送一个 HTTP 响应；extra_header 可为 NULL（例如 Set-Cookie） */
void http_respond(int fd, int status, const char *ctype,
                  const char *body, int body_len, const char *extra_header);

/* 发送纯文本响应 */
void http_respond_text(int fd, int status, const char *msg);

/* URL 解码：%E4%B8%AD -> 中，'+' -> 空格 */
int  url_decode(const char *src, char *dst, int cap);

/* 从表单正文里取出某个字段，例如 form_get("a=1&b=2", "b", out, sizeof out) */
int  form_get(const char *body, const char *key, char *out, int cap);

/* 把字符串转义成 JSON 字符串内部的格式（处理引号、反斜杠、换行） */
void json_escape(const char *src, char *dst, int cap);

#endif

/* ==================== 二、数据层声明（原 db.h） ==================== */
#ifndef DB_H
#define DB_H

/*
 * db.h —— 数据层
 * 用最朴素的“全局数组 + 文本文件”保存数据：
 *   data/db.txt 每行一条记录，用 Tab 分隔，程序启动时读入内存，改动后整体写回。
 * 初学者只要会看 struct 和数组，就能看懂全部数据。
 */

#define MAX_CLASSES   20
#define MAX_COURSES   50
#define MAX_STUDENTS  300
#define MAX_SCORES    3000
#define MAX_ANNOUNCES 30

#define DB_FILE "data/db.txt"

/* 班级，例如：物联263 */
typedef struct {
    int  id;
    char code[32];  /* 班级代号，课程、学生都用它关联 */
    char name[48];  /* 展示名称 */
} ClassInfo;

/* 课程 */
typedef struct {
    int  id;
    char name[64];
    char class_code[32];
    double credit;          /* 学分 */
    int  dimension;         /* 六维能力：0编程 1算法 2硬件 3网络 4系统 5创新 */
    int  published;         /* 0=草稿，1=已发布给学生 */
    char publish_time[24];
} Course;

/* 学生 */
typedef struct {
    int  id;
    char sid[32];       /* 学号 */
    char name[32];
    char class_code[32];
    char account[40];   /* 登录账号，默认等于学号 */
    char password[40];
} Student;

/* 一条成绩 = 课程 + 学号 */
typedef struct {
    int    course_id;
    char   sid[32];
    double score;
    int    published;
    char   updated[24];
    char   comment[160];    /* 曹老师给这位学生的简短评语 */
} Score;

/* 公告 */
typedef struct {
    int  id;
    char title[64];
    char content[512];
    char time[24];
} Announce;

/* 老师（本系统只有一位“曹老师”） */
typedef struct {
    char account[40];
    char password[40];
    char name[32];
} Teacher;

/* 所有数据都是全局的，api.c 直接读写，简单透明 */
extern Teacher   g_teacher;

extern ClassInfo g_classes[MAX_CLASSES];
extern int       g_class_count;

extern Course    g_courses[MAX_COURSES];
extern int       g_course_count;

extern Student   g_students[MAX_STUDENTS];
extern int       g_student_count;

extern Score     g_scores[MAX_SCORES];
extern int       g_score_count;

extern Announce  g_announces[MAX_ANNOUNCES];
extern int       g_announce_count;

/* 初始化：能读到 data/db.txt 就读，读不到就生成初始数据（曹老师 + 4 位学生） */
void db_init(void);

/* 把内存里的数据整体写回文件 */
int  db_save(void);

/* 数据版本号：任何修改都会 +1，前端靠它判断“要不要刷新” */
int  db_version(void);
void db_bump(void); /* 版本号 +1 并立即保存 */

/* 当前时间字符串，格式：2026-12-13 15:30 */
const char *now_str(char *buf, int cap);

/* 各类数据的下一个可用 id */
int db_next_class_id(void);
int db_next_course_id(void);
int db_next_student_id(void);
int db_next_announce_id(void);

/* 查找 */
Student *db_find_student_by_account(const char *account);
Student *db_find_student_by_sid(const char *sid);
Student *db_find_student_by_id(int id);
Course  *db_find_course(int id);
ClassInfo *db_find_class(const char *code);
Score   *db_find_score(int course_id, const char *sid);

#endif

/* ==================== 三、接口声明（原 api.h） ==================== */
#ifndef API_H
#define API_H


/* 处理 /api/... 请求；返回 1 表示已处理，0 表示不是接口路径 */
int api_handle(int fd, HttpRequest *req);

#endif

/* ==================== 四、内嵌网页资源 ==================== */
static const char WEB_INDEX_HTML[] =
    "<!DOCTYPE html>\n"
    "<html lang=\"zh-CN\">\n"
    "<head>\n"
    "<meta charset=\"utf-8\">\n"
    "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1, viewport-fit=cover\">\n"
    "<meta name=\"theme-color\" content=\"#4f46e5\">\n"
    "<meta name=\"apple-mobile-web-app-capable\" content=\"yes\">\n"
    "<meta name=\"apple-mobile-web-app-title\" content=\"成绩管理\">\n"
    "<title>学生成绩管理系统</title>\n"
    "<link rel=\"manifest\" href=\"manifest.webmanifest\">\n"
    "<link rel=\"icon\" href=\"icon.svg\" type=\"image/svg+xml\">\n"
    "<link rel=\"stylesheet\" href=\"style.css\">\n"
    "</head>\n"
    "<body>\n"
    "\n"
    "<!-- ============ 登录页 ============ -->\n"
    "<section id=\"loginView\" class=\"login-wrap\">\n"
    "  <div class=\"login-card\">\n"
    "    <div class=\"brand\">\n"
    "      <div class=\"brand-logo\">成</div>\n"
    "      <div>\n"
    "        <h1>学生成绩管理系统</h1>\n"
    "        <p>曹老师 · 物联网工程</p>\n"
    "      </div>\n"
    "    </div>\n"
    "\n"
    "    <div class=\"seg\" id=\"roleSeg\">\n"
    "      <button type=\"button\" class=\"seg-btn active\" data-role=\"teacher\">老师登录</button>\n"
    "      <button type=\"button\" class=\"seg-btn\" data-role=\"student\">学生登录</button>\n"
    "    </div>\n"
    "\n"
    "    <label class=\"field-label\" for=\"loginAccount\">账号</label>\n"
    "    <input id=\"loginAccount\" class=\"input\" placeholder=\"老师：cao　学生：学号\" autocomplete=\"username\">\n"
    "\n"
    "    <label class=\"field-label\" for=\"loginPassword\">密码</label>\n"
    "    <input id=\"loginPassword\" class=\"input\" type=\"password\" placeholder=\"默认 123456\" autocomplete=\"current-password\">\n"
    "\n"
    "    <button id=\"loginBtn\" class=\"btn primary block\">登 录</button>\n"
    "    <p class=\"hint\" id=\"loginHint\">演示账号：老师 cao / 123456，学生 326195000x1 / 123456</p>\n"
    "  </div>\n"
    "</section>\n"
    "\n"
    "<!-- ============ 主界面 ============ -->\n"
    "<section id=\"appView\" hidden>\n"
    "  <header class=\"topbar\">\n"
    "    <div class=\"topbar-inner\">\n"
    "      <div class=\"logo-sm\">成</div>\n"
    "      <div class=\"who\">\n"
    "        <strong id=\"whoName\">—</strong>\n"
    "        <span id=\"whoMeta\">—</span>\n"
    "      </div>\n"
    "      <button id=\"logoutBtn\" class=\"btn ghost sm\">退出</button>\n"
    "    </div>\n"
    "  </header>\n"
    "\n"
    "  <nav class=\"tabs\" id=\"tabs\"></nav>\n"
    "  <div id=\"syncBar\" class=\"sync-bar\" hidden>检测到新的数据，保存当前修改后会自动同步</div>\n"
    "\n"
    "  <main id=\"page\" class=\"page\"></main>\n"
    "  <div id=\"toast\" class=\"toast\"></div>\n"
    "</section>\n"
    "\n"
    "<!-- ============ 通用弹窗 ============ -->\n"
    "<div id=\"modal\" class=\"modal\" hidden>\n"
    "  <div class=\"modal-card\">\n"
    "    <h3 id=\"modalTitle\"></h3>\n"
    "    <div id=\"modalBody\"></div>\n"
    "    <div class=\"modal-actions\">\n"
    "      <button class=\"btn ghost\" id=\"modalCancel\">取消</button>\n"
    "      <button class=\"btn primary\" id=\"modalOk\">确定</button>\n"
    "    </div>\n"
    "  </div>\n"
    "</div>\n"
    "\n"
    "<script src=\"app.js\"></script>\n"
    "</body>\n"
    "</html>\n"
    "\n"
    ;

static const char WEB_STYLE_CSS[] =
    "/* ============================================================\n"
    "   style.css —— 手机优先的界面样式\n"
    "   桌面端自动变宽，手机端自动单列；不需要任何 UI 框架。\n"
    "   ============================================================ */\n"
    "\n"
    ":root {\n"
    "  --brand: #4f46e5;\n"
    "  --brand-2: #0ea5e9;\n"
    "  --ink: #0f172a;\n"
    "  --muted: #64748b;\n"
    "  --line: #e5e9f2;\n"
    "  --bg: #f4f6fb;\n"
    "  --card: #ffffff;\n"
    "  --ok: #10b981;\n"
    "  --warn: #f59e0b;\n"
    "  --danger: #ef4444;\n"
    "  --radius: 16px;\n"
    "  --shadow: 0 10px 30px rgba(15, 23, 42, .07);\n"
    "}\n"
    "\n"
    "* { box-sizing: border-box; -webkit-tap-highlight-color: transparent; }\n"
    "\n"
    "html, body { margin: 0; padding: 0; }\n"
    "\n"
    "body {\n"
    "  font-family: \"PingFang SC\", \"Microsoft YaHei\", \"Segoe UI\", system-ui, -apple-system, sans-serif;\n"
    "  color: var(--ink);\n"
    "  background:\n"
    "    radial-gradient(900px 500px at 10% -10%, #e0e7ff 0%, transparent 60%),\n"
    "    radial-gradient(800px 500px at 110% 0%, #e0f2fe 0%, transparent 55%),\n"
    "    var(--bg);\n"
    "  min-height: 100vh;\n"
    "  font-size: 15px;\n"
    "  line-height: 1.55;\n"
    "}\n"
    "\n"
    "h1, h2, h3, p { margin: 0; }\n"
    "button { font-family: inherit; cursor: pointer; }\n"
    "input, select, textarea { font-family: inherit; font-size: 15px; color: var(--ink); }\n"
    "[hidden] { display: none !important; }\n"
    "\n"
    "/* ---------------- 登录页 ---------------- */\n"
    "\n"
    ".login-wrap {\n"
    "  min-height: 100vh;\n"
    "  display: flex;\n"
    "  align-items: center;\n"
    "  justify-content: center;\n"
    "  padding: 24px 18px;\n"
    "}\n"
    "\n"
    ".login-card {\n"
    "  width: 100%;\n"
    "  max-width: 400px;\n"
    "  background: var(--card);\n"
    "  border: 1px solid var(--line);\n"
    "  border-radius: 24px;\n"
    "  box-shadow: 0 24px 60px rgba(15, 23, 42, .12);\n"
    "  padding: 28px 24px 22px;\n"
    "}\n"
    "\n"
    ".brand { display: flex; align-items: center; gap: 14px; margin-bottom: 22px; }\n"
    "\n"
    ".brand-logo, .logo-sm {\n"
    "  display: flex;\n"
    "  align-items: center;\n"
    "  justify-content: center;\n"
    "  color: #fff;\n"
    "  background: linear-gradient(135deg, var(--brand), var(--brand-2));\n"
    "  font-weight: 800;\n"
    "  box-shadow: 0 8px 18px rgba(79, 70, 229, .35);\n"
    "}\n"
    "\n"
    ".brand-logo { width: 52px; height: 52px; border-radius: 16px; font-size: 24px; }\n"
    ".logo-sm { width: 34px; height: 34px; border-radius: 11px; font-size: 17px; }\n"
    "\n"
    ".brand h1 { font-size: 19px; letter-spacing: .3px; }\n"
    ".brand p { color: var(--muted); font-size: 12.5px; margin-top: 2px; }\n"
    "\n"
    ".seg {\n"
    "  display: flex;\n"
    "  background: #f1f4fa;\n"
    "  border-radius: 12px;\n"
    "  padding: 4px;\n"
    "  margin-bottom: 18px;\n"
    "}\n"
    "\n"
    ".seg-btn {\n"
    "  flex: 1;\n"
    "  border: 0;\n"
    "  background: transparent;\n"
    "  color: var(--muted);\n"
    "  font-weight: 600;\n"
    "  padding: 9px 0;\n"
    "  border-radius: 9px;\n"
    "  transition: .18s;\n"
    "}\n"
    "\n"
    ".seg-btn.active {\n"
    "  background: #fff;\n"
    "  color: var(--brand);\n"
    "  box-shadow: 0 2px 8px rgba(15, 23, 42, .08);\n"
    "}\n"
    "\n"
    ".field-label {\n"
    "  display: block;\n"
    "  font-size: 12.5px;\n"
    "  font-weight: 600;\n"
    "  color: var(--muted);\n"
    "  margin: 14px 0 6px;\n"
    "}\n"
    "\n"
    ".input, .select, .textarea {\n"
    "  width: 100%;\n"
    "  border: 1px solid var(--line);\n"
    "  background: #fbfcfe;\n"
    "  border-radius: 12px;\n"
    "  padding: 12px 14px;\n"
    "  outline: none;\n"
    "  transition: .18s;\n"
    "}\n"
    "\n"
    ".input:focus, .select:focus, .textarea:focus {\n"
    "  border-color: #a5b4fc;\n"
    "  background: #fff;\n"
    "  box-shadow: 0 0 0 4px rgba(99, 102, 241, .12);\n"
    "}\n"
    "\n"
    ".textarea { min-height: 96px; resize: vertical; }\n"
    "\n"
    ".hint { color: var(--muted); font-size: 12px; text-align: center; margin-top: 14px; }\n"
    "\n"
    "/* ---------------- 按钮 ---------------- */\n"
    "\n"
    ".btn {\n"
    "  display: inline-flex;\n"
    "  align-items: center;\n"
    "  justify-content: center;\n"
    "  gap: 6px;\n"
    "  border: 1px solid transparent;\n"
    "  border-radius: 11px;\n"
    "  padding: 10px 16px;\n"
    "  font-size: 14px;\n"
    "  font-weight: 600;\n"
    "  background: #eef1f8;\n"
    "  color: #334155;\n"
    "  transition: .16s;\n"
    "  min-height: 42px;\n"
    "}\n"
    "\n"
    ".btn:active { transform: translateY(1px); }\n"
    ".btn.block { width: 100%; margin-top: 18px; min-height: 46px; }\n"
    ".btn.sm { padding: 6px 12px; min-height: 34px; font-size: 13px; border-radius: 9px; }\n"
    "\n"
    ".btn.primary {\n"
    "  color: #fff;\n"
    "  background: linear-gradient(135deg, var(--brand), var(--brand-2));\n"
    "  box-shadow: 0 8px 18px rgba(79, 70, 229, .28);\n"
    "}\n"
    "\n"
    ".btn.ghost { background: #fff; border-color: var(--line); }\n"
    ".btn.soft { background: #eef2ff; color: var(--brand); }\n"
    ".btn.danger { background: #fef2f2; color: var(--danger); border-color: #fecaca; }\n"
    ".btn.ok { background: #ecfdf5; color: #047857; border-color: #a7f3d0; }\n"
    ".btn:disabled { opacity: .5; cursor: not-allowed; box-shadow: none; }\n"
    "\n"
    "/* ---------------- 顶栏 / 导航 ---------------- */\n"
    "\n"
    ".topbar {\n"
    "  background: linear-gradient(135deg, var(--brand), var(--brand-2));\n"
    "  color: #fff;\n"
    "  position: sticky;\n"
    "  top: 0;\n"
    "  z-index: 30;\n"
    "  box-shadow: 0 8px 24px rgba(79, 70, 229, .22);\n"
    "}\n"
    "\n"
    ".topbar-inner {\n"
    "  max-width: 1100px;\n"
    "  margin: 0 auto;\n"
    "  padding: 12px 16px;\n"
    "  display: flex;\n"
    "  align-items: center;\n"
    "  gap: 12px;\n"
    "}\n"
    "\n"
    ".topbar .logo-sm { background: rgba(255, 255, 255, .2); box-shadow: none; }\n"
    ".who { flex: 1; min-width: 0; line-height: 1.25; }\n"
    ".who strong { display: block; font-size: 15px; }\n"
    ".who span { font-size: 12px; opacity: .82; }\n"
    "\n"
    ".topbar .btn.ghost {\n"
    "  background: rgba(255, 255, 255, .16);\n"
    "  border-color: rgba(255, 255, 255, .28);\n"
    "  color: #fff;\n"
    "}\n"
    "\n"
    ".tabs {\n"
    "  position: sticky;\n"
    "  top: 58px;\n"
    "  z-index: 25;\n"
    "  background: rgba(244, 246, 251, .92);\n"
    "  backdrop-filter: blur(10px);\n"
    "  border-bottom: 1px solid var(--line);\n"
    "  padding: 8px 16px;\n"
    "  display: flex;\n"
    "  gap: 8px;\n"
    "  overflow-x: auto;\n"
    "  scrollbar-width: none;\n"
    "  max-width: 100%;\n"
    "}\n"
    "\n"
    ".tabs::-webkit-scrollbar { display: none; }\n"
    "\n"
    ".tab {\n"
    "  flex: 0 0 auto;\n"
    "  border: 0;\n"
    "  background: transparent;\n"
    "  color: var(--muted);\n"
    "  font-weight: 600;\n"
    "  font-size: 14px;\n"
    "  padding: 8px 14px;\n"
    "  border-radius: 999px;\n"
    "  white-space: nowrap;\n"
    "}\n"
    "\n"
    ".tab.active {\n"
    "  background: #fff;\n"
    "  color: var(--brand);\n"
    "  box-shadow: 0 3px 10px rgba(15, 23, 42, .08);\n"
    "}\n"
    "\n"
    ".sync-bar {\n"
    "  max-width: 1100px;\n"
    "  margin: 10px auto 0;\n"
    "  padding: 8px 16px;\n"
    "  color: #92400e;\n"
    "  background: #fffbeb;\n"
    "  border: 1px solid #fde68a;\n"
    "  border-radius: 10px;\n"
    "  font-size: 13px;\n"
    "  text-align: center;\n"
    "  width: calc(100% - 32px);\n"
    "}\n"
    "\n"
    ".page {\n"
    "  max-width: 1100px;\n"
    "  margin: 0 auto;\n"
    "  padding: 18px 16px calc(40px + env(safe-area-inset-bottom));\n"
    "}\n"
    "\n"
    ".page-head {\n"
    "  display: flex;\n"
    "  align-items: flex-end;\n"
    "  justify-content: space-between;\n"
    "  gap: 12px;\n"
    "  margin-bottom: 14px;\n"
    "  flex-wrap: wrap;\n"
    "}\n"
    "\n"
    ".page-head h2 { font-size: 20px; letter-spacing: .2px; }\n"
    ".page-head .sub { color: var(--muted); font-size: 12.5px; margin-top: 2px; }\n"
    "\n"
    ".toolbar {\n"
    "  display: flex;\n"
    "  align-items: center;\n"
    "  gap: 10px;\n"
    "  flex-wrap: wrap;\n"
    "}\n"
    "\n"
    ".toolbar .select { width: auto; min-width: 220px; max-width: 100%; }\n"
    ".toolbar .input.search { width: 200px; }\n"
    "\n"
    "/* ---------------- 卡片 / 统计 ---------------- */\n"
    "\n"
    ".card {\n"
    "  background: var(--card);\n"
    "  border: 1px solid var(--line);\n"
    "  border-radius: var(--radius);\n"
    "  box-shadow: var(--shadow);\n"
    "  padding: 18px;\n"
    "}\n"
    "\n"
    ".card + .card { margin-top: 14px; }\n"
    "\n"
    ".stats {\n"
    "  display: grid;\n"
    "  grid-template-columns: repeat(4, 1fr);\n"
    "  gap: 12px;\n"
    "  margin-bottom: 14px;\n"
    "}\n"
    "\n"
    ".stat {\n"
    "  background: var(--card);\n"
    "  border: 1px solid var(--line);\n"
    "  border-radius: 14px;\n"
    "  padding: 14px 16px;\n"
    "  box-shadow: var(--shadow);\n"
    "}\n"
    "\n"
    ".stat .k { color: var(--muted); font-size: 12px; }\n"
    ".stat .v { font-size: 24px; font-weight: 800; margin-top: 2px; letter-spacing: .3px; }\n"
    ".stat .v small { font-size: 12px; font-weight: 600; color: var(--muted); margin-left: 2px; }\n"
    "\n"
    ".grid-2 { display: grid; grid-template-columns: 1fr 1fr; gap: 14px; }\n"
    ".grid-3 { display: grid; grid-template-columns: repeat(3, 1fr); gap: 14px; }\n"
    "\n"
    "/* ---------------- 表格 ---------------- */\n"
    "\n"
    ".table-wrap {\n"
    "  overflow-x: auto;\n"
    "  border: 1px solid var(--line);\n"
    "  border-radius: 14px;\n"
    "  background: #fff;\n"
    "  box-shadow: var(--shadow);\n"
    "}\n"
    "\n"
    "table { width: 100%; border-collapse: collapse; min-width: 560px; }\n"
    "\n"
    "th, td {\n"
    "  text-align: left;\n"
    "  padding: 12px 14px;\n"
    "  border-bottom: 1px solid #f0f2f8;\n"
    "  font-size: 14px;\n"
    "  white-space: nowrap;\n"
    "}\n"
    "\n"
    "th {\n"
    "  background: #f8fafc;\n"
    "  color: var(--muted);\n"
    "  font-size: 12px;\n"
    "  font-weight: 700;\n"
    "  letter-spacing: .4px;\n"
    "}\n"
    "\n"
    "tbody tr:last-child td { border-bottom: 0; }\n"
    "tbody tr:hover { background: #fafbff; }\n"
    "\n"
    ".mono { font-family: ui-monospace, Consolas, monospace; font-size: 13px; }\n"
    "\n"
    ".score-input {\n"
    "  width: 88px;\n"
    "  text-align: center;\n"
    "  font-weight: 700;\n"
    "  border: 1px solid var(--line);\n"
    "  border-radius: 9px;\n"
    "  padding: 7px 8px;\n"
    "  background: #fbfcfe;\n"
    "}\n"
    "\n"
    ".score-input:focus { outline: none; border-color: #a5b4fc; box-shadow: 0 0 0 3px rgba(99,102,241,.12); background: #fff; }\n"
    ".score-input.warn { border-color: #fcd34d; background: #fffbeb; }\n"
    "\n"
    ".badge {\n"
    "  display: inline-flex;\n"
    "  align-items: center;\n"
    "  gap: 5px;\n"
    "  padding: 3px 9px;\n"
    "  border-radius: 999px;\n"
    "  font-size: 11.5px;\n"
    "  font-weight: 700;\n"
    "}\n"
    "\n"
    ".badge.green { color: #047857; background: #ecfdf5; }\n"
    ".badge.amber { color: #b45309; background: #fffbeb; }\n"
    ".badge.blue { color: #1d4ed8; background: #eff6ff; }\n"
    ".badge.gray { color: #475569; background: #f1f5f9; }\n"
    "\n"
    ".dot { width: 6px; height: 6px; border-radius: 50%; background: currentColor; }\n"
    "\n"
    ".actions { display: flex; gap: 8px; flex-wrap: wrap; }\n"
    "\n"
    "/* ---------------- 课程卡片 ---------------- */\n"
    "\n"
    ".course-card { display: flex; flex-direction: column; gap: 10px; }\n"
    ".course-top { display: flex; align-items: flex-start; justify-content: space-between; gap: 10px; }\n"
    ".course-name { font-size: 16px; font-weight: 700; }\n"
    ".course-meta { color: var(--muted); font-size: 12.5px; margin-top: 3px; }\n"
    "\n"
    ".empty {\n"
    "  text-align: center;\n"
    "  color: var(--muted);\n"
    "  padding: 46px 18px;\n"
    "  font-size: 14px;\n"
    "}\n"
    "\n"
    ".empty b { display: block; color: var(--ink); font-size: 15px; margin-bottom: 4px; }\n"
    "\n"
    "/* ---------------- 学生成绩 ---------------- */\n"
    "\n"
    ".hero {\n"
    "  display: flex;\n"
    "  align-items: center;\n"
    "  gap: 22px;\n"
    "  background: linear-gradient(135deg, #4338ca, #0ea5e9);\n"
    "  color: #fff;\n"
    "  border-radius: 20px;\n"
    "  padding: 22px;\n"
    "  box-shadow: 0 18px 40px rgba(67, 56, 202, .28);\n"
    "  margin-bottom: 14px;\n"
    "  flex-wrap: wrap;\n"
    "}\n"
    "\n"
    ".ring {\n"
    "  width: 118px;\n"
    "  height: 118px;\n"
    "  border-radius: 50%;\n"
    "  display: flex;\n"
    "  align-items: center;\n"
    "  justify-content: center;\n"
    "  position: relative;\n"
    "  flex: 0 0 auto;\n"
    "  background: conic-gradient(#fff 0deg, rgba(255,255,255,.22) 0deg);\n"
    "}\n"
    "\n"
    ".ring::before {\n"
    "  content: \"\";\n"
    "  position: absolute;\n"
    "  inset: 9px;\n"
    "  border-radius: 50%;\n"
    "  background: #4338ca;\n"
    "}\n"
    "\n"
    ".ring .ring-text { position: relative; text-align: center; line-height: 1.1; }\n"
    ".ring .ring-text strong { font-size: 27px; display: block; }\n"
    ".ring .ring-text span { font-size: 11px; opacity: .8; }\n"
    "\n"
    ".hero-info { flex: 1; min-width: 180px; }\n"
    ".hero-info h2 { font-size: 20px; }\n"
    ".hero-info p { opacity: .85; font-size: 13px; margin-top: 4px; }\n"
    "\n"
    ".hero-chips { display: flex; gap: 18px; margin-top: 14px; flex-wrap: wrap; }\n"
    ".hero-chips div span { display: block; font-size: 11px; opacity: .75; }\n"
    ".hero-chips div strong { font-size: 18px; }\n"
    "\n"
    ".score-card {\n"
    "  display: flex;\n"
    "  align-items: center;\n"
    "  gap: 16px;\n"
    "  padding: 16px 18px;\n"
    "  background: #fff;\n"
    "  border: 1px solid var(--line);\n"
    "  border-radius: 14px;\n"
    "  box-shadow: var(--shadow);\n"
    "}\n"
    "\n"
    ".score-card + .score-card { margin-top: 10px; }\n"
    ".score-card .info { flex: 1; min-width: 0; }\n"
    ".score-card .name { font-weight: 700; }\n"
    ".score-card .meta { color: var(--muted); font-size: 12px; margin-top: 2px; }\n"
    ".score-card .num { font-size: 26px; font-weight: 800; letter-spacing: .5px; }\n"
    ".score-card .num.pass { color: #059669; }\n"
    ".score-card .num.fail { color: var(--danger); }\n"
    ".score-card .num.none { color: #cbd5e1; font-size: 15px; font-weight: 600; }\n"
    "\n"
    ".bar { height: 7px; background: #eef2f7; border-radius: 999px; margin-top: 8px; overflow: hidden; }\n"
    ".bar i { display: block; height: 100%; border-radius: 999px; background: linear-gradient(90deg, var(--brand), var(--brand-2)); }\n"
    ".bar i.fail { background: linear-gradient(90deg, #f87171, #ef4444); }\n"
    "\n"
    "/* ---------------- 公告 ---------------- */\n"
    "\n"
    ".notice {\n"
    "  border-left: 4px solid var(--brand);\n"
    "  background: #fff;\n"
    "  border-radius: 10px;\n"
    "  padding: 14px 16px;\n"
    "  border-top: 1px solid var(--line);\n"
    "  border-right: 1px solid var(--line);\n"
    "  border-bottom: 1px solid var(--line);\n"
    "}\n"
    "\n"
    ".notice + .notice { margin-top: 10px; }\n"
    ".notice h4 { font-size: 15px; margin-bottom: 4px; }\n"
    ".notice p { color: #475569; font-size: 13.5px; white-space: pre-wrap; }\n"
    ".notice time { display: block; color: #94a3b8; font-size: 11.5px; margin-top: 8px; }\n"
    ".notice-row { display: flex; justify-content: space-between; gap: 10px; align-items: flex-start; }\n"
    "\n"
    "/* ---------------- 表单 ---------------- */\n"
    "\n"
    ".form-grid { display: grid; grid-template-columns: 1fr 1fr; gap: 14px; }\n"
    ".form-item label { display: block; font-size: 12.5px; color: var(--muted); font-weight: 600; margin-bottom: 6px; }\n"
    ".form-item.full { grid-column: 1 / -1; }\n"
    "\n"
    "/* ---------------- 弹窗 / 提示 ---------------- */\n"
    "\n"
    ".modal {\n"
    "  position: fixed;\n"
    "  inset: 0;\n"
    "  z-index: 60;\n"
    "  background: rgba(15, 23, 42, .45);\n"
    "  display: flex;\n"
    "  align-items: center;\n"
    "  justify-content: center;\n"
    "  padding: 18px;\n"
    "  backdrop-filter: blur(2px);\n"
    "}\n"
    "\n"
    ".modal-card {\n"
    "  width: 100%;\n"
    "  max-width: 460px;\n"
    "  background: #fff;\n"
    "  border-radius: 18px;\n"
    "  padding: 22px;\n"
    "  box-shadow: 0 30px 80px rgba(15, 23, 42, .35);\n"
    "  max-height: 88vh;\n"
    "  overflow-y: auto;\n"
    "  animation: pop .18s ease-out;\n"
    "}\n"
    "\n"
    "@keyframes pop { from { transform: scale(.96); opacity: .6; } to { transform: scale(1); opacity: 1; } }\n"
    "\n"
    ".modal-card h3 { font-size: 17px; margin-bottom: 14px; }\n"
    ".modal-actions { display: flex; justify-content: flex-end; gap: 10px; margin-top: 20px; }\n"
    ".modal-actions .btn { min-width: 86px; }\n"
    "\n"
    ".toast {\n"
    "  position: fixed;\n"
    "  left: 50%;\n"
    "  bottom: 28px;\n"
    "  transform: translate(-50%, 20px);\n"
    "  background: rgba(15, 23, 42, .92);\n"
    "  color: #fff;\n"
    "  font-size: 13.5px;\n"
    "  padding: 10px 18px;\n"
    "  border-radius: 999px;\n"
    "  opacity: 0;\n"
    "  pointer-events: none;\n"
    "  transition: .25s;\n"
    "  z-index: 80;\n"
    "  max-width: 90vw;\n"
    "  text-align: center;\n"
    "}\n"
    "\n"
    ".toast.show { opacity: 1; transform: translate(-50%, 0); }\n"
    "\n"
    "/* ---------------- 学情看板与六维分析 ---------------- */\n"
    "\n"
    ".card-title {\n"
    "  display: flex;\n"
    "  align-items: baseline;\n"
    "  justify-content: space-between;\n"
    "  gap: 10px;\n"
    "  font-size: 16px;\n"
    "  font-weight: 800;\n"
    "  margin-bottom: 16px;\n"
    "}\n"
    "\n"
    ".card-title span, .section-title span { color: var(--muted); font-size: 11.5px; font-weight: 500; }\n"
    "\n"
    ".dashboard-grid { display: grid; grid-template-columns: 1.25fr .75fr; gap: 14px; margin-bottom: 14px; }\n"
    ".analysis-grid { display: grid; grid-template-columns: 1.1fr .9fr; gap: 14px; margin-bottom: 20px; }\n"
    ".table-wrap.plain { box-shadow: none; border-radius: 10px; }\n"
    ".table-wrap.plain table { min-width: 520px; }\n"
    "\n"
    ".dist-row { display: grid; grid-template-columns: 58px 1fr 48px; gap: 10px; align-items: center; margin: 13px 0; font-size: 12.5px; }\n"
    ".dist-row > span { color: var(--muted); font-weight: 600; }\n"
    ".dist-row > b { text-align: right; font-size: 12px; }\n"
    ".dist-track { height: 12px; border-radius: 99px; background: #f0f2f8; overflow: hidden; }\n"
    ".dist-track i { display: block; height: 100%; border-radius: 99px; min-width: 2px; transition: width .5s ease; }\n"
    "\n"
    ".leader-row { display: flex; align-items: center; gap: 11px; padding: 11px 0; border-bottom: 1px solid #f0f2f8; }\n"
    ".leader-row:last-child { border: 0; }\n"
    ".leader-rank { width: 29px; height: 29px; display: grid; place-items: center; border-radius: 9px; background: #f1f5f9; color: #64748b; font-weight: 800; font-size: 13px; }\n"
    ".leader-rank.rank-1 { background: #fef3c7; color: #b45309; }\n"
    ".leader-rank.rank-2 { background: #e2e8f0; color: #475569; }\n"
    ".leader-rank.rank-3 { background: #ffedd5; color: #c2410c; }\n"
    ".leader-info { flex: 1; min-width: 0; }\n"
    ".leader-info b, .leader-info span { display: block; }\n"
    ".leader-info span { font-size: 11px; color: var(--muted); }\n"
    ".leader-row > strong { font-size: 19px; color: var(--brand); }\n"
    "\n"
    ".risk-item { display: flex; justify-content: space-between; align-items: center; padding: 10px 12px; border-radius: 10px; background: #fff7f7; margin-top: 8px; }\n"
    ".risk-item b, .risk-item span { display: block; }\n"
    ".risk-item span { font-size: 11.5px; color: var(--muted); }\n"
    ".risk-item strong { color: var(--danger); font-size: 18px; }\n"
    ".success-empty b { color: #059669; }\n"
    "\n"
    ".mini-analysis { margin-bottom: 14px; padding: 14px 18px; }\n"
    ".mini-analysis summary { cursor: pointer; font-weight: 700; color: var(--brand); }\n"
    ".mini-analysis .distribution { margin-top: 16px; }\n"
    ".analysis-note { color: var(--muted); font-size: 13px; margin-top: 12px; padding-top: 12px; border-top: 1px solid var(--line); }\n"
    ".comment-input { min-width: 180px; padding: 8px 10px; font-size: 13px; }\n"
    "\n"
    ".radar-card { padding-bottom: 12px; }\n"
    ".radar { width: 100%; max-height: 340px; display: block; }\n"
    ".radar-grid { fill: none; stroke: #dfe5ef; stroke-width: 1; }\n"
    ".radar-axis { stroke: #e8edf5; stroke-width: 1; }\n"
    ".radar-own { fill: url(#radarFill); stroke: #4f46e5; stroke-width: 2.2; stroke-linejoin: round; }\n"
    ".radar-class { fill: rgba(14,165,233,.06); stroke: #38bdf8; stroke-width: 1.5; stroke-dasharray: 5 4; }\n"
    ".radar-point { fill: #4f46e5; stroke: #fff; stroke-width: 1.5; }\n"
    ".radar-label { fill: #475569; font-size: 12px; font-weight: 700; }\n"
    ".radar-label tspan { fill: #4f46e5; font-size: 11px; }\n"
    ".radar-legend { display: flex; justify-content: center; gap: 22px; font-size: 11.5px; color: var(--muted); }\n"
    ".radar-legend span { display: flex; align-items: center; gap: 6px; }\n"
    ".radar-legend i { width: 16px; height: 5px; border-radius: 5px; }\n"
    ".radar-legend i.own { background: #4f46e5; }\n"
    ".radar-legend i.class { background: #38bdf8; }\n"
    "\n"
    ".insight-list > div { padding: 13px 0; border-bottom: 1px solid #f0f2f8; }\n"
    ".insight-list > div:last-child { border: 0; }\n"
    ".insight-list b { display: block; font-size: 16px; margin: 5px 0 2px; }\n"
    ".insight-list p { color: var(--muted); font-size: 12.5px; }\n"
    ".insight-label { display: inline-block; color: #475569; background: #f1f5f9; border-radius: 6px; padding: 2px 7px; font-size: 10.5px; font-weight: 700; }\n"
    ".insight-label.good { color: #047857; background: #ecfdf5; }\n"
    ".insight-label.focus { color: #b45309; background: #fffbeb; }\n"
    "\n"
    ".hero-title { display: flex; align-items: center; gap: 10px; }\n"
    ".champion-badge { font-size: 11px; padding: 3px 9px; border-radius: 99px; background: #fde68a; color: #92400e; font-weight: 800; }\n"
    ".section-title { font-size: 16px; font-weight: 800; margin: 20px 0 10px; display: flex; justify-content: space-between; align-items: baseline; }\n"
    ".score-card.rich { display: block; }\n"
    ".score-main { display: flex; align-items: center; gap: 16px; }\n"
    ".score-result { text-align: center; min-width: 65px; }\n"
    ".grade-tag { font-size: 10px; color: var(--muted); }\n"
    ".compare-row { display: flex; flex-wrap: wrap; gap: 8px 20px; margin-top: 12px; padding-top: 10px; border-top: 1px dashed var(--line); color: var(--muted); font-size: 12px; }\n"
    ".compare-row b { color: var(--ink); }\n"
    ".compare-row .up { color: #059669; }\n"
    ".compare-row .down { color: #dc2626; }\n"
    ".teacher-comment { margin-top: 10px; padding: 10px 12px; border-radius: 9px; background: #f5f7ff; color: #475569; font-size: 12.5px; }\n"
    ".teacher-comment b { color: var(--brand); margin-right: 8px; }\n"
    ".report-footer { display: none; }\n"
    "\n"
    "/* ---------------- 手机适配 ---------------- */\n"
    "\n"
    "@media (max-width: 760px) {\n"
    "  .stats { grid-template-columns: repeat(2, 1fr); }\n"
    "  .grid-2, .grid-3 { grid-template-columns: 1fr; }\n"
    "  .page { padding: 14px 12px calc(32px + env(safe-area-inset-bottom)); }\n"
    "  .page-head h2 { font-size: 18px; }\n"
    "  .toolbar { width: 100%; }\n"
    "  .toolbar .select { flex: 1; min-width: 0; }\n"
    "  .toolbar .input.search { flex: 1; width: auto; }\n"
    "  .hide-sm { display: none; }\n"
    "  .topbar-inner { padding: 10px 12px; }\n"
    "  .tabs { top: 54px; padding: 7px 12px; }\n"
    "  .login-card { padding: 24px 18px 18px; }\n"
    "  .hero { padding: 18px; gap: 16px; }\n"
    "  .ring { width: 100px; height: 100px; }\n"
    "  .form-grid { grid-template-columns: 1fr; }\n"
    "  .card { padding: 15px; }\n"
    "  th, td { padding: 10px 12px; }\n"
    "  .dashboard-grid, .analysis-grid { grid-template-columns: 1fr; }\n"
    "  .radar { max-height: 310px; }\n"
    "  .compare-row { gap: 6px 12px; }\n"
    "  .score-main { gap: 10px; }\n"
    "  .comment-input { min-width: 150px; }\n"
    "}\n"
    "\n"
    "/* 打印成绩单：隐藏操作按钮，只保留报告内容 */\n"
    "@media print {\n"
    "  body { background: #fff; font-size: 12px; }\n"
    "  .topbar, .tabs, .sync-bar, .no-print, .toast, .modal { display: none !important; }\n"
    "  .page { max-width: none; padding: 0; }\n"
    "  .hero { color-adjust: exact; -webkit-print-color-adjust: exact; print-color-adjust: exact; box-shadow: none; }\n"
    "  .card, .score-card { box-shadow: none; break-inside: avoid; }\n"
    "  .analysis-grid { grid-template-columns: 1fr 1fr; }\n"
    "  .radar { max-height: 300px; }\n"
    "  .report-footer { display: block; text-align: center; color: #94a3b8; font-size: 10px; margin-top: 22px; padding-top: 10px; border-top: 1px solid #e2e8f0; }\n"
    "}\n"
    "\n"
    ;

static const char WEB_APP_JS[] =
    "/* ============================================================\n"
    "   app.js —— 前端逻辑（原生 JS，无框架）\n"
    "   老师端：成绩录入 / 学生 / 课程 / 班级 / 公告 / 设置\n"
    "   学生端：我的成绩 / 公告 / 设置\n"
    "   数据全部来自 C 服务器，每 3 秒检查一次版本号，实现实时同步。\n"
    "   ============================================================ */\n"
    "\n"
    "const state = {\n"
    "  me: null,\n"
    "  classes: [],\n"
    "  courses: [],\n"
    "  students: [],\n"
    "  scores: [],\n"
    "  announces: [],\n"
    "  analysis: [],\n"
    "  summary: null,\n"
    "  version: 0,\n"
    "  tab: 'dashboard',\n"
    "  currentCourse: 0,\n"
    "  courseFilter: '',\n"
    "  dirty: false\n"
    "};\n"
    "\n"
    "const $ = (sel, root = document) => root.querySelector(sel);\n"
    "const $$ = (sel, root = document) => Array.from(root.querySelectorAll(sel));\n"
    "\n"
    "function esc(v) {\n"
    "  return String(v == null ? '' : v).replace(/[&<>\"']/g, c => ({\n"
    "    '&': '&amp;', '<': '&lt;', '>': '&gt;', '\"': '&quot;', \"'\": '&#39;'\n"
    "  }[c]));\n"
    "}\n"
    "\n"
    "function fmtScore(v) {\n"
    "  return (Math.abs(v - Math.round(v)) < 0.05) ? String(Math.round(v)) : v.toFixed(1);\n"
    "}\n"
    "\n"
    "/* ---------------- 网络请求 ---------------- */\n"
    "\n"
    "async function api(path, data) {\n"
    "  const isPost = data !== undefined && data !== null;\n"
    "  const opt = { method: isPost ? 'POST' : 'GET', headers: {} };\n"
    "  if (isPost) {\n"
    "    opt.headers['Content-Type'] = 'application/x-www-form-urlencoded';\n"
    "    opt.body = new URLSearchParams(data).toString();\n"
    "  }\n"
    "  let res;\n"
    "  try {\n"
    "    res = await fetch(path, opt);\n"
    "  } catch (e) {\n"
    "    toast('无法连接服务器，请确认服务已启动');\n"
    "    return { ok: false, msg: '网络错误' };\n"
    "  }\n"
    "  if (res.status === 401) {\n"
    "    state.me = null;\n"
    "    showLogin();\n"
    "    throw new Error('未登录');\n"
    "  }\n"
    "  const json = await res.json();\n"
    "  if (!json.ok && json.msg) toast(json.msg);\n"
    "  return json;\n"
    "}\n"
    "\n"
    "function applyData(r) {\n"
    "  state.me = r.me;\n"
    "  state.classes = r.classes || [];\n"
    "  state.courses = r.courses || [];\n"
    "  state.students = r.students || [];\n"
    "  state.scores = r.scores || [];\n"
    "  state.announces = r.announces || [];\n"
    "  state.analysis = r.analysis || [];\n"
    "  state.summary = r.summary || null;\n"
    "  state.version = r.version;\n"
    "  state.dirty = false;\n"
    "  $('#syncBar').hidden = true;\n"
    "}\n"
    "\n"
    "async function loadAll(silent) {\n"
    "  const r = await api('/api/bootstrap');\n"
    "  if (!r.ok) return;\n"
    "  applyData(r);\n"
    "  renderAll();\n"
    "}\n"
    "\n"
    "/* ---------------- 提示 / 弹窗 ---------------- */\n"
    "\n"
    "let toastTimer = null;\n"
    "function toast(msg) {\n"
    "  const el = $('#toast');\n"
    "  el.textContent = msg;\n"
    "  el.classList.add('show');\n"
    "  clearTimeout(toastTimer);\n"
    "  toastTimer = setTimeout(() => el.classList.remove('show'), 2200);\n"
    "}\n"
    "\n"
    "let modalOnOk = null;\n"
    "\n"
    "function openModal(title, bodyHtml, onOk, okText) {\n"
    "  $('#modalTitle').textContent = title;\n"
    "  $('#modalBody').innerHTML = bodyHtml;\n"
    "  $('#modalOk').textContent = okText || '保存';\n"
    "  $('#modal').hidden = false;\n"
    "  modalOnOk = onOk || null;\n"
    "}\n"
    "\n"
    "function closeModal() {\n"
    "  $('#modal').hidden = true;\n"
    "  modalOnOk = null;\n"
    "}\n"
    "\n"
    "$('#modalCancel').addEventListener('click', closeModal);\n"
    "$('#modal').addEventListener('click', e => { if (e.target.id === 'modal') closeModal(); });\n"
    "$('#modalOk').addEventListener('click', async () => {\n"
    "  if (!modalOnOk) { closeModal(); return; }\n"
    "  const btn = $('#modalOk');\n"
    "  btn.disabled = true;\n"
    "  try {\n"
    "    const keep = await modalOnOk();\n"
    "    if (keep !== false) closeModal();\n"
    "  } catch (e) {\n"
    "    /* api() 已经提示过错误 */\n"
    "  } finally {\n"
    "    btn.disabled = false;\n"
    "  }\n"
    "});\n"
    "\n"
    "function confirmDialog(title, text, onYes, danger) {\n"
    "  openModal(title,\n"
    "    '<p style=\"color:#475569;font-size:14px;line-height:1.8\">' + esc(text) + '</p>',\n"
    "    async () => { await onYes(); },\n"
    "    danger ? '删除' : '确认');\n"
    "}\n"
    "\n"
    "/* ---------------- 登录 / 退出 ---------------- */\n"
    "\n"
    "let loginRole = 'teacher';\n"
    "\n"
    "$('#roleSeg').addEventListener('click', e => {\n"
    "  const btn = e.target.closest('.seg-btn');\n"
    "  if (!btn) return;\n"
    "  loginRole = btn.dataset.role;\n"
    "  $$('#roleSeg .seg-btn').forEach(b => b.classList.toggle('active', b === btn));\n"
    "  $('#loginHint').textContent = loginRole === 'teacher'\n"
    "    ? '演示账号：老师 cao / 123456'\n"
    "    : '演示账号：326195000x1 / 123456（学号即账号）';\n"
    "  $('#loginAccount').placeholder = loginRole === 'teacher' ? '老师账号：cao' : '学生学号，如 326195000x1';\n"
    "  $('#loginAccount').focus();\n"
    "});\n"
    "\n"
    "async function doLogin() {\n"
    "  const account = $('#loginAccount').value.trim();\n"
    "  const password = $('#loginPassword').value;\n"
    "  if (!account) { toast('请输入账号'); return; }\n"
    "\n"
    "  const btn = $('#loginBtn');\n"
    "  btn.disabled = true;\n"
    "  btn.textContent = '登录中…';\n"
    "  try {\n"
    "    const r = await api('/api/login', { role: loginRole, account, password });\n"
    "    if (!r.ok) return;\n"
    "    state.tab = r.me.role === 'teacher' ? 'dashboard' : 'scores';\n"
    "    state.currentCourse = 0;\n"
    "    await loadAll(true);\n"
    "    showApp();\n"
    "    toast('欢迎，' + r.me.name);\n"
    "  } catch (e) {\n"
    "    /* 忽略：错误信息已提示 */\n"
    "  } finally {\n"
    "    btn.disabled = false;\n"
    "    btn.textContent = '登 录';\n"
    "  }\n"
    "}\n"
    "\n"
    "$('#loginBtn').addEventListener('click', doLogin);\n"
    "$('#loginPassword').addEventListener('keydown', e => { if (e.key === 'Enter') doLogin(); });\n"
    "$('#loginAccount').addEventListener('keydown', e => { if (e.key === 'Enter') doLogin(); });\n"
    "\n"
    "$('#logoutBtn').addEventListener('click', async () => {\n"
    "  try { await fetch('/api/logout', { method: 'POST' }); } catch (e) {}\n"
    "  state.me = null;\n"
    "  showLogin();\n"
    "  toast('已退出登录');\n"
    "});\n"
    "\n"
    "function showLogin() {\n"
    "  $('#appView').hidden = true;\n"
    "  $('#loginView').hidden = false;\n"
    "  $('#loginPassword').value = '';\n"
    "}\n"
    "\n"
    "function showApp() {\n"
    "  $('#loginView').hidden = true;\n"
    "  $('#appView').hidden = false;\n"
    "  renderAll();\n"
    "}\n"
    "\n"
    "/* ---------------- 标签页 ---------------- */\n"
    "\n"
    "const TABS = {\n"
    "  teacher: [\n"
    "    { key: 'dashboard', label: '学情看板' },\n"
    "    { key: 'scores', label: '成绩录入' },\n"
    "    { key: 'students', label: '学生管理' },\n"
    "    { key: 'courses', label: '课程管理' },\n"
    "    { key: 'classes', label: '班级管理' },\n"
    "    { key: 'announces', label: '公告' },\n"
    "    { key: 'settings', label: '账号设置' }\n"
    "  ],\n"
    "  student: [\n"
    "    { key: 'scores', label: '我的成绩' },\n"
    "    { key: 'announces', label: '公告' },\n"
    "    { key: 'settings', label: '账号设置' }\n"
    "  ]\n"
    "};\n"
    "\n"
    "function renderTabs() {\n"
    "  const tabs = TABS[state.me.role];\n"
    "  $('#tabs').innerHTML = tabs.map(t =>\n"
    "    '<button class=\"tab' + (t.key === state.tab ? ' active' : '') + '\" data-tab=\"' + t.key + '\">' + t.label + '</button>'\n"
    "  ).join('');\n"
    "}\n"
    "\n"
    "$('#tabs').addEventListener('click', e => {\n"
    "  const btn = e.target.closest('.tab');\n"
    "  if (!btn) return;\n"
    "  state.tab = btn.dataset.tab;\n"
    "  state.dirty = false;\n"
    "  renderAll();\n"
    "});\n"
    "\n"
    "/* ---------------- 总渲染 ---------------- */\n"
    "\n"
    "function renderAll() {\n"
    "  if (!state.me) return;\n"
    "  $('#whoName').textContent = state.me.name;\n"
    "  $('#whoMeta').textContent = state.me.role === 'teacher'\n"
    "    ? '老师端 · 账号 ' + state.me.account\n"
    "    : '学生端 · ' + state.me.class + ' · 学号 ' + state.me.sid;\n"
    "\n"
    "  const allowed = TABS[state.me.role].map(t => t.key);\n"
    "  if (!allowed.includes(state.tab)) state.tab = state.me.role === 'teacher' ? 'dashboard' : 'scores';\n"
    "\n"
    "  renderTabs();\n"
    "\n"
    "  if (state.me.role === 'teacher') {\n"
    "    if (state.tab === 'dashboard') renderTeacherDashboard();\n"
    "    else if (state.tab === 'scores') renderTeacherScores();\n"
    "    else if (state.tab === 'students') renderTeacherStudents();\n"
    "    else if (state.tab === 'courses') renderTeacherCourses();\n"
    "    else if (state.tab === 'classes') renderTeacherClasses();\n"
    "    else if (state.tab === 'announces') renderAnnounces(true);\n"
    "    else renderSettings();\n"
    "  } else {\n"
    "    if (state.tab === 'scores') renderStudentScores();\n"
    "    else if (state.tab === 'announces') renderAnnounces(false);\n"
    "    else renderSettings();\n"
    "  }\n"
    "}\n"
    "\n"
    "/* ---------------- 通用片段 ---------------- */\n"
    "\n"
    "function classOptions(selected) {\n"
    "  if (!state.classes.length) return '<option value=\"\">（请先创建班级）</option>';\n"
    "  return state.classes.map(c =>\n"
    "    '<option value=\"' + esc(c.code) + '\"' + (c.code === selected ? ' selected' : '') + '>' +\n"
    "    esc(c.code) + ' · ' + esc(c.name) + '</option>'\n"
    "  ).join('');\n"
    "}\n"
    "\n"
    "function emptyCard(title, sub, actionHtml) {\n"
    "  return '<div class=\"card\"><div class=\"empty\"><b>' + esc(title) + '</b>' +\n"
    "    esc(sub || '') + (actionHtml ? '<div style=\"margin-top:16px\">' + actionHtml + '</div>' : '') +\n"
    "    '</div></div>';\n"
    "}\n"
    "\n"
    "/* ---------------- 学情分析工具 ---------------- */\n"
    "\n"
    "const DIMENSIONS = ['编程基础', '算法思维', '硬件实践', '网络通信', '系统能力', '创新实践'];\n"
    "\n"
    "function average(list) {\n"
    "  return list.length ? list.reduce((a, b) => a + b, 0) / list.length : 0;\n"
    "}\n"
    "\n"
    "function scoreGpa(score) {\n"
    "  if (score >= 90) return 4.0;\n"
    "  if (score >= 85) return 3.7;\n"
    "  if (score >= 82) return 3.3;\n"
    "  if (score >= 78) return 3.0;\n"
    "  if (score >= 75) return 2.7;\n"
    "  if (score >= 72) return 2.3;\n"
    "  if (score >= 68) return 2.0;\n"
    "  if (score >= 64) return 1.5;\n"
    "  if (score >= 60) return 1.0;\n"
    "  return 0;\n"
    "}\n"
    "\n"
    "function gradeLabel(score) {\n"
    "  if (score >= 90) return '优秀';\n"
    "  if (score >= 80) return '良好';\n"
    "  if (score >= 70) return '中等';\n"
    "  if (score >= 60) return '合格';\n"
    "  return '待提升';\n"
    "}\n"
    "\n"
    "function distributionHtml(values) {\n"
    "  const buckets = [\n"
    "    { label: '90-100', count: values.filter(v => v >= 90).length, color: '#10b981' },\n"
    "    { label: '80-89', count: values.filter(v => v >= 80 && v < 90).length, color: '#22c55e' },\n"
    "    { label: '70-79', count: values.filter(v => v >= 70 && v < 80).length, color: '#0ea5e9' },\n"
    "    { label: '60-69', count: values.filter(v => v >= 60 && v < 70).length, color: '#f59e0b' },\n"
    "    { label: '0-59', count: values.filter(v => v < 60).length, color: '#ef4444' }\n"
    "  ];\n"
    "  const max = Math.max(1, ...buckets.map(b => b.count));\n"
    "  return '<div class=\"distribution\">' + buckets.map(b =>\n"
    "    '<div class=\"dist-row\"><span>' + b.label + '</span>' +\n"
    "    '<div class=\"dist-track\"><i style=\"width:' + (b.count / max * 100) + '%;background:' + b.color + '\"></i></div>' +\n"
    "    '<b>' + b.count + ' 人</b></div>'\n"
    "  ).join('') + '</div>';\n"
    "}\n"
    "\n"
    "function studentAverages() {\n"
    "  return state.students.map(s => {\n"
    "    const own = state.scores.filter(g => g.sid === s.sid);\n"
    "    let sum = 0, credit = 0;\n"
    "    own.forEach(g => {\n"
    "      const c = state.courses.find(x => x.id === g.course);\n"
    "      if (!c) return;\n"
    "      sum += g.score * c.credit;\n"
    "      credit += c.credit;\n"
    "    });\n"
    "    return { student: s, count: own.length, avg: credit ? sum / credit : null };\n"
    "  }).sort((a, b) => (b.avg || 0) - (a.avg || 0));\n"
    "}\n"
    "\n"
    "/* 纯 SVG 六维雷达图，不需要联网加载图表库 */\n"
    "function radarSvg(rows) {\n"
    "  const cx = 200, cy = 158, radius = 102;\n"
    "  const point = (ratio, i, extra) => {\n"
    "    const angle = -Math.PI / 2 + i * Math.PI / 3;\n"
    "    const r = (extra || radius) * ratio;\n"
    "    return [cx + Math.cos(angle) * r, cy + Math.sin(angle) * r];\n"
    "  };\n"
    "  const polygon = values => values.map((v, i) => {\n"
    "    const p = point(Math.max(0, Math.min(100, v || 0)) / 100, i);\n"
    "    return p[0].toFixed(1) + ',' + p[1].toFixed(1);\n"
    "  }).join(' ');\n"
    "\n"
    "  const ownValues = [], classValues = [];\n"
    "  DIMENSIONS.forEach((name, dim) => {\n"
    "    const selected = rows.filter(r => r.course.dimension === dim && r.score !== null);\n"
    "    ownValues.push(selected.length ? average(selected.map(r => r.score)) : 0);\n"
    "    const stats = selected.map(r => state.analysis.find(a => a.course === r.course.id)).filter(Boolean);\n"
    "    classValues.push(stats.length ? average(stats.map(a => a.avg)) : 0);\n"
    "  });\n"
    "\n"
    "  let html = '<svg class=\"radar\" viewBox=\"0 0 400 326\" role=\"img\" aria-label=\"六维能力雷达图\">';\n"
    "  html += '<defs><linearGradient id=\"radarFill\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\">' +\n"
    "    '<stop offset=\"0\" stop-color=\"#4f46e5\" stop-opacity=\".5\"/><stop offset=\"1\" stop-color=\"#0ea5e9\" stop-opacity=\".18\"/>' +\n"
    "    '</linearGradient></defs>';\n"
    "  [0.25, 0.5, 0.75, 1].forEach(level => {\n"
    "    html += '<polygon class=\"radar-grid\" points=\"' + polygon([100,100,100,100,100,100].map(() => level * 100)) + '\"/>';\n"
    "  });\n"
    "  for (let i = 0; i < 6; i++) {\n"
    "    const p = point(1, i);\n"
    "    html += '<line class=\"radar-axis\" x1=\"' + cx + '\" y1=\"' + cy + '\" x2=\"' + p[0] + '\" y2=\"' + p[1] + '\"/>';\n"
    "  }\n"
    "  if (classValues.some(Boolean)) {\n"
    "    html += '<polygon class=\"radar-class\" points=\"' + polygon(classValues) + '\"/>';\n"
    "  }\n"
    "  if (ownValues.some(Boolean)) {\n"
    "    html += '<polygon class=\"radar-own\" points=\"' + polygon(ownValues) + '\"/>';\n"
    "    ownValues.forEach((v, i) => {\n"
    "      if (!v) return;\n"
    "      const p = point(v / 100, i);\n"
    "      html += '<circle class=\"radar-point\" cx=\"' + p[0] + '\" cy=\"' + p[1] + '\" r=\"3.5\"/>';\n"
    "    });\n"
    "  }\n"
    "  DIMENSIONS.forEach((name, i) => {\n"
    "    const p = point(1, i, radius + 34);\n"
    "    const value = ownValues[i] ? fmtScore(ownValues[i]) : '—';\n"
    "    html += '<text class=\"radar-label\" x=\"' + p[0] + '\" y=\"' + p[1] + '\" text-anchor=\"middle\">' + name +\n"
    "      '<tspan x=\"' + p[0] + '\" dy=\"15\">' + value + '</tspan></text>';\n"
    "  });\n"
    "  return html + '</svg>';\n"
    "}\n"
    "\n"
    "/* ---------------- 老师：学情看板 ---------------- */\n"
    "\n"
    "function renderTeacherDashboard() {\n"
    "  const values = state.scores.map(g => g.score);\n"
    "  const leaderboard = studentAverages();\n"
    "  const published = state.courses.filter(c => c.published).length;\n"
    "  const failList = [];\n"
    "  state.scores.forEach(g => {\n"
    "    if (g.score >= 60) return;\n"
    "    const s = state.students.find(x => x.sid === g.sid);\n"
    "    const c = state.courses.find(x => x.id === g.course);\n"
    "    if (s && c) failList.push({ student: s, course: c, score: g.score });\n"
    "  });\n"
    "\n"
    "  const courseRows = state.courses.map(c => {\n"
    "    const gs = state.scores.filter(g => g.course === c.id);\n"
    "    const vals = gs.map(g => g.score);\n"
    "    const pass = vals.length ? vals.filter(v => v >= 60).length / vals.length * 100 : 0;\n"
    "    return '<tr><td><b>' + esc(c.name) + '</b><div class=\"course-meta\">' + esc(c.class) + ' · ' +\n"
    "      DIMENSIONS[c.dimension] + '</div></td>' +\n"
    "      '<td>' + gs.length + ' 人</td><td>' + (vals.length ? fmtScore(average(vals)) : '—') + '</td>' +\n"
    "      '<td>' + (vals.length ? fmtScore(pass) + '%' : '—') + '</td>' +\n"
    "      '<td>' + (c.published ? '<span class=\"badge green\">已发布</span>' : '<span class=\"badge amber\">草稿</span>') + '</td>' +\n"
    "      '<td><button class=\"btn soft sm\" data-course=\"' + c.id + '\">录入 / 发布</button></td></tr>';\n"
    "  }).join('');\n"
    "\n"
    "  const leaders = leaderboard.filter(x => x.avg !== null).slice(0, 5).map((x, i) =>\n"
    "    '<div class=\"leader-row\"><span class=\"leader-rank rank-' + (i + 1) + '\">' + (i + 1) + '</span>' +\n"
    "    '<div class=\"leader-info\"><b>' + esc(x.student.name) + '</b><span>' + esc(x.student.sid) + ' · ' + x.count + ' 门</span></div>' +\n"
    "    '<strong>' + fmtScore(x.avg) + '</strong></div>'\n"
    "  ).join('');\n"
    "\n"
    "  const risks = failList.slice(0, 8).map(x =>\n"
    "    '<div class=\"risk-item\"><div><b>' + esc(x.student.name) + '</b><span>' + esc(x.course.name) + '</span></div>' +\n"
    "    '<strong>' + fmtScore(x.score) + '</strong></div>'\n"
    "  ).join('');\n"
    "\n"
    "  $('#page').innerHTML =\n"
    "    '<div class=\"page-head\"><div><h2>学情看板</h2><div class=\"sub\">成绩、预警和课程进度集中在这里</div></div>' +\n"
    "      '<button class=\"btn primary\" id=\"quickEntry\">录入 / 发布成绩</button></div>' +\n"
    "    '<div class=\"stats\">' +\n"
    "      stat('学生总数', state.students.length + '<small> 人</small>') +\n"
    "      stat('已发布课程', published + '<small>/ ' + state.courses.length + ' 门</small>') +\n"
    "      stat('全班平均分', values.length ? fmtScore(average(values)) : '—') +\n"
    "      stat('待关注', failList.length + '<small> 条不及格</small>') +\n"
    "    '</div>' +\n"
    "    '<div class=\"dashboard-grid\">' +\n"
    "      '<div class=\"card\"><div class=\"card-title\">成绩分布 <span>按全部已录入成绩统计</span></div>' +\n"
    "        (values.length ? distributionHtml(values) : '<div class=\"empty\">还没有成绩</div>') + '</div>' +\n"
    "      '<div class=\"card\"><div class=\"card-title\">学霸榜 <span>学分加权平均分</span></div>' +\n"
    "        (leaders || '<div class=\"empty\">还没有成绩</div>') + '</div>' +\n"
    "    '</div>' +\n"
    "    '<div class=\"dashboard-grid\">' +\n"
    "      '<div class=\"card\"><div class=\"card-title\">课程进度 <span>点击可直接录入</span></div>' +\n"
    "        (courseRows ? '<div class=\"table-wrap plain\"><table><thead><tr><th>课程</th><th>录入</th><th>均分</th><th>及格率</th><th>状态</th><th></th></tr></thead><tbody>' +\n"
    "          courseRows + '</tbody></table></div>' : '<div class=\"empty\">先创建课程</div>') + '</div>' +\n"
    "      '<div class=\"card\"><div class=\"card-title\">学业预警 <span>不及格成绩</span></div>' +\n"
    "        (risks || '<div class=\"empty success-empty\"><b>当前没有预警</b>所有已录入成绩均已及格</div>') + '</div>' +\n"
    "    '</div>';\n"
    "\n"
    "  $('#quickEntry').addEventListener('click', () => { state.tab = 'scores'; renderAll(); });\n"
    "  $$('#page [data-course]').forEach(btn => btn.addEventListener('click', () => {\n"
    "    state.currentCourse = parseInt(btn.dataset.course, 10);\n"
    "    state.tab = 'scores';\n"
    "    renderAll();\n"
    "  }));\n"
    "}\n"
    "\n"
    "/* ---------------- 老师：成绩录入 ---------------- */\n"
    "\n"
    "function renderTeacherScores() {\n"
    "  if (!state.courses.length) {\n"
    "    $('#page').innerHTML = '<div class=\"page-head\"><div><h2>成绩录入</h2>' +\n"
    "      '<div class=\"sub\">还没有课程，先创建课程再录成绩</div></div></div>' +\n"
    "      emptyCard('暂无课程', '课程需要绑定一个班级', '<button class=\"btn primary\" id=\"goCourses\">去创建课程</button>');\n"
    "    $('#goCourses').addEventListener('click', () => { state.tab = 'courses'; renderAll(); });\n"
    "    return;\n"
    "  }\n"
    "\n"
    "  if (!state.courses.some(c => c.id === state.currentCourse)) state.currentCourse = state.courses[0].id;\n"
    "  const course = state.courses.find(c => c.id === state.currentCourse);\n"
    "  const students = state.students.filter(s => s.class === course.class);\n"
    "  const scores = state.scores.filter(g => g.course === course.id);\n"
    "\n"
    "  const values = students.map(s => {\n"
    "    const g = scores.find(x => x.sid === s.sid);\n"
    "    return g ? g.score : null;\n"
    "  });\n"
    "  const entered = values.filter(v => v !== null);\n"
    "  const avg = entered.length ? entered.reduce((a, b) => a + b, 0) / entered.length : 0;\n"
    "  const max = entered.length ? Math.max.apply(null, entered) : 0;\n"
    "  const passRate = entered.length ? entered.filter(v => v >= 60).length / entered.length * 100 : 0;\n"
    "\n"
    "  const options = state.classes.map(cl => {\n"
    "    const list = state.courses.filter(c => c.class === cl.code);\n"
    "    if (!list.length) return '';\n"
    "    return '<optgroup label=\"' + esc(cl.code) + '\">' + list.map(c =>\n"
    "      '<option value=\"' + c.id + '\"' + (c.id === course.id ? ' selected' : '') + '>' +\n"
    "      esc(c.name) + (c.published ? '（已发布）' : '（草稿）') + '</option>'\n"
    "    ).join('') + '</optgroup>';\n"
    "  }).join('');\n"
    "\n"
    "  $('#page').innerHTML =\n"
    "    '<div class=\"page-head\"><div><h2>成绩录入</h2>' +\n"
    "      '<div class=\"sub\">填写成绩 → 保存 → 发布，学生端 3 秒内自动收到</div></div>' +\n"
    "      '<div class=\"actions\">' +\n"
    "        '<button class=\"btn soft\" id=\"saveScoresTop\">保存草稿</button>' +\n"
    "        (course.published\n"
    "          ? '<button class=\"btn danger\" id=\"withdrawScoresTop\">撤回发布</button>'\n"
    "          : '<button class=\"btn primary\" id=\"publishScoresTop\">发布成绩</button>') +\n"
    "      '</div></div>' +\n"
    "\n"
    "    '<div class=\"toolbar\" style=\"margin-bottom:14px\">' +\n"
    "      '<select id=\"courseSelect\" class=\"select\">' + options + '</select>' +\n"
    "      '<span class=\"badge blue\">' + DIMENSIONS[course.dimension] + '</span>' +\n"
    "      (course.published\n"
    "        ? '<span class=\"badge green\"><i class=\"dot\"></i>已发布</span>'\n"
    "        : '<span class=\"badge amber\"><i class=\"dot\"></i>草稿未发布</span>') +\n"
    "      '<a class=\"btn ghost sm\" href=\"/api/export?course_id=' + course.id + '\">导出 CSV</a>' +\n"
    "    '</div>' +\n"
    "\n"
    "    '<div class=\"stats\">' +\n"
    "      stat('已录入', entered.length + '<small>/ ' + students.length + ' 人</small>') +\n"
    "      stat('平均分', entered.length ? fmtScore(avg) : '—') +\n"
    "      stat('最高分', entered.length ? fmtScore(max) : '—') +\n"
    "      stat('及格率', entered.length ? fmtScore(passRate) + '<small>%</small>' : '—') +\n"
    "    '</div>' +\n"
    "\n"
    "    (entered.length ? '<details class=\"card mini-analysis\"><summary>本课成绩分布与难度分析</summary>' +\n"
    "      distributionHtml(entered) +\n"
    "      '<p class=\"analysis-note\">' + (avg >= 85 ? '整体掌握优秀，可以增加拓展任务。' :\n"
    "        avg >= 75 ? '整体掌握良好，建议关注中低分段。' :\n"
    "        avg >= 60 ? '整体基本达标，建议加强薄弱环节练习。' : '整体均分偏低，建议安排集中复习。') +\n"
    "      ' 当前有 ' + entered.filter(v => v < 60).length + ' 位学生需要重点关注。</p></details>' : '') +\n"
    "\n"
    "    '<div class=\"card\">' +\n"
    "      '<div class=\"toolbar\" style=\"justify-content:space-between;margin-bottom:12px\">' +\n"
    "        '<span class=\"sub\" id=\"saveState\">修改后点“保存草稿”，再点“发布成绩”</span>' +\n"
    "        '<div class=\"actions\">' +\n"
    "          '<button class=\"btn soft\" id=\"saveScores\">保存草稿</button>' +\n"
    "          (course.published\n"
    "            ? '<button class=\"btn danger\" id=\"withdrawScores\">撤回发布</button>'\n"
    "            : '<button class=\"btn primary\" id=\"publishScores\">发布成绩</button>') +\n"
    "        '</div>' +\n"
    "      '</div>' +\n"
    "      (students.length ? scoreTable(students, scores, course) : emptyCard('这个班级还没有学生', '请先到“学生管理”添加学生')) +\n"
    "    '</div>';\n"
    "\n"
    "  $('#courseSelect').addEventListener('change', e => {\n"
    "    state.currentCourse = parseInt(e.target.value, 10);\n"
    "    state.dirty = false;\n"
    "    renderAll();\n"
    "  });\n"
    "\n"
    "  $$('#page .score-input, #page .comment-input').forEach(inp => {\n"
    "    inp.addEventListener('input', () => {\n"
    "      state.dirty = true;\n"
    "      if (inp.classList.contains('score-input')) {\n"
    "        const v = parseFloat(inp.value);\n"
    "        inp.classList.toggle('warn', inp.value !== '' && (isNaN(v) || v < 0 || v > 100));\n"
    "      }\n"
    "      const st = $('#saveState');\n"
    "      if (st) st.textContent = '有未保存的修改';\n"
    "    });\n"
    "  });\n"
    "\n"
    "  const doSave = () => saveScores(course);\n"
    "  const doPublish = () => confirmDialog('发布成绩', '发布后，' + course.class + ' 的学生会立即看到《' + course.name + '》的成绩。', async () => {\n"
    "    /* 先把当前输入框里的成绩存起来，再发布，避免发布的是旧数据 */\n"
    "    if (state.dirty && !(await saveScores(course, true))) return;\n"
    "    const r = await api('/api/score/publish', { course_id: course.id, action: 'publish' });\n"
    "    if (r.ok) { await loadAll(true); toast('已发布，学生端会立即收到'); }\n"
    "  });\n"
    "  const doWithdraw = () => confirmDialog('撤回发布', '撤回后学生将看不到《' + course.name + '》的成绩，确定撤回吗？', async () => {\n"
    "    const r = await api('/api/score/publish', { course_id: course.id, action: 'withdraw' });\n"
    "    if (r.ok) { await loadAll(true); toast('已撤回，学生端同步隐藏'); }\n"
    "  });\n"
    "\n"
    "  $('#saveScores').addEventListener('click', doSave);\n"
    "  $('#saveScoresTop').addEventListener('click', doSave);\n"
    "\n"
    "  if (course.published) {\n"
    "    $('#withdrawScores').addEventListener('click', doWithdraw);\n"
    "    $('#withdrawScoresTop').addEventListener('click', doWithdraw);\n"
    "  } else {\n"
    "    $('#publishScores').addEventListener('click', doPublish);\n"
    "    $('#publishScoresTop').addEventListener('click', doPublish);\n"
    "  }\n"
    "}\n"
    "\n"
    "function stat(k, v) {\n"
    "  return '<div class=\"stat\"><div class=\"k\">' + esc(k) + '</div><div class=\"v\">' + v + '</div></div>';\n"
    "}\n"
    "\n"
    "function scoreTable(students, scores, course) {\n"
    "  const rows = students.map(s => {\n"
    "    const g = scores.find(x => x.sid === s.sid);\n"
    "    const status = g\n"
    "      ? (course.published ? '<span class=\"badge green\">已发布</span>' : '<span class=\"badge amber\">草稿</span>')\n"
    "      : '<span class=\"badge gray\">未录入</span>';\n"
    "    return '<tr>' +\n"
    "      '<td class=\"mono\">' + esc(s.sid) + '</td>' +\n"
    "      '<td>' + esc(s.name) + '</td>' +\n"
    "      '<td><input class=\"score-input\" data-sid=\"' + esc(s.sid) + '\" inputmode=\"decimal\" ' +\n"
    "        'placeholder=\"0-100\" value=\"' + (g ? esc(fmtScore(g.score)) : '') + '\"></td>' +\n"
    "      '<td><input class=\"input comment-input\" data-sid=\"' + esc(s.sid) + '\" maxlength=\"45\" ' +\n"
    "        'placeholder=\"一句话评语\" value=\"' + (g ? esc(g.comment || '') : '') + '\"></td>' +\n"
    "      '<td>' + status + '</td>' +\n"
    "    '</tr>';\n"
    "  }).join('');\n"
    "\n"
    "  return '<div class=\"table-wrap\"><table id=\"scoreTable\">' +\n"
    "    '<thead><tr><th>学号</th><th>姓名</th><th>成绩</th><th>老师评语</th><th>状态</th></tr></thead>' +\n"
    "    '<tbody>' + rows + '</tbody></table></div>';\n"
    "}\n"
    "\n"
    "async function saveScores(course, quiet) {\n"
    "  const inputs = $$('#page .score-input');\n"
    "  const parts = [];\n"
    "\n"
    "  for (const inp of inputs) {\n"
    "    const raw = inp.value.trim();\n"
    "    const commentInput = $('#page .comment-input[data-sid=\"' + inp.dataset.sid + '\"]');\n"
    "    /* | 和 ; 是本系统的简单分隔符，评语里自动换成中文符号 */\n"
    "    const comment = (commentInput ? commentInput.value.trim() : '')\n"
    "      .replace(/[|;]/g, '，').replace(/[\\r\\n]/g, ' ');\n"
    "    if (raw !== '') {\n"
    "      const v = parseFloat(raw);\n"
    "      if (isNaN(v) || v < 0 || v > 100) {\n"
    "        toast('成绩必须是 0 到 100 之间的数字');\n"
    "        inp.focus();\n"
    "        return false;\n"
    "      }\n"
    "    }\n"
    "    parts.push(inp.dataset.sid + '|' + raw + '|' + comment);\n"
    "  }\n"
    "\n"
    "  const r = await api('/api/score/batch', {\n"
    "    course_id: course.id,\n"
    "    items: parts.join(';')\n"
    "  });\n"
    "  if (!r.ok) return false;\n"
    "\n"
    "  state.dirty = false;\n"
    "  await loadAll(true);\n"
    "  if (!quiet) toast('成绩已保存');\n"
    "  return true;\n"
    "}\n"
    "\n"
    "/* ---------------- 老师：学生管理 ---------------- */\n"
    "\n"
    "function renderTeacherStudents() {\n"
    "  const rows = state.students.map(s => {\n"
    "    const search = (s.sid + ' ' + s.name + ' ' + s.class + ' ' + s.account).toLowerCase();\n"
    "    return '<tr data-search=\"' + esc(search) + '\">' +\n"
    "      '<td class=\"mono\">' + esc(s.sid) + '</td>' +\n"
    "      '<td>' + esc(s.name) + '</td>' +\n"
    "      '<td>' + esc(s.class) + '</td>' +\n"
    "      '<td class=\"mono hide-sm\">' + esc(s.account) + '</td>' +\n"
    "      '<td class=\"mono hide-sm\">' + esc(s.password) + '</td>' +\n"
    "      '<td><div class=\"actions\">' +\n"
    "        '<button class=\"btn ghost sm\" data-edit=\"' + s.id + '\">编辑</button>' +\n"
    "        '<button class=\"btn danger sm\" data-del=\"' + s.id + '\">删除</button>' +\n"
    "      '</div></td>' +\n"
    "    '</tr>';\n"
    "  }).join('');\n"
    "\n"
    "  $('#page').innerHTML =\n"
    "    '<div class=\"page-head\"><div><h2>学生管理</h2>' +\n"
    "      '<div class=\"sub\">共 ' + state.students.length + ' 位学生，可修改学号、班级、登录密码</div></div>' +\n"
    "      '<div class=\"toolbar\">' +\n"
    "        '<input id=\"searchStudent\" class=\"input search\" placeholder=\"搜索学号 / 姓名\">' +\n"
    "        '<button class=\"btn primary\" id=\"addStudent\">新增学生</button>' +\n"
    "      '</div>' +\n"
    "    '</div>' +\n"
    "    (state.students.length\n"
    "      ? '<div class=\"table-wrap\"><table id=\"studentTable\"><thead><tr>' +\n"
    "        '<th>学号</th><th>姓名</th><th>班级</th>' +\n"
    "        '<th class=\"hide-sm\">账号</th><th class=\"hide-sm\">密码</th><th>操作</th>' +\n"
    "        '</tr></thead><tbody>' + rows + '</tbody></table></div>'\n"
    "      : emptyCard('还没有学生', '点右上角“新增学生”开始添加'));\n"
    "\n"
    "  const search = $('#searchStudent');\n"
    "  if (search) {\n"
    "    search.addEventListener('input', () => {\n"
    "      const q = search.value.trim().toLowerCase();\n"
    "      $$('#studentTable tbody tr').forEach(tr => {\n"
    "        tr.hidden = q !== '' && tr.dataset.search.indexOf(q) < 0;\n"
    "      });\n"
    "    });\n"
    "  }\n"
    "\n"
    "  const add = $('#addStudent');\n"
    "  if (add) add.addEventListener('click', () => openStudentModal(null));\n"
    "\n"
    "  $$('#page [data-edit]').forEach(btn => {\n"
    "    btn.addEventListener('click', () => {\n"
    "      const s = state.students.find(x => x.id === parseInt(btn.dataset.edit, 10));\n"
    "      if (s) openStudentModal(s);\n"
    "    });\n"
    "  });\n"
    "\n"
    "  $$('#page [data-del]').forEach(btn => {\n"
    "    btn.addEventListener('click', () => {\n"
    "      const s = state.students.find(x => x.id === parseInt(btn.dataset.del, 10));\n"
    "      if (!s) return;\n"
    "      confirmDialog('删除学生', '删除《' + s.name + '》后，其所有成绩也会一起删除，确定吗？', async () => {\n"
    "        const r = await api('/api/student/delete', { id: s.id });\n"
    "        if (r.ok) { await loadAll(true); toast('已删除'); }\n"
    "      }, true);\n"
    "    });\n"
    "  });\n"
    "}\n"
    "\n"
    "function openStudentModal(s) {\n"
    "  const isNew = !s;\n"
    "  if (!state.classes.length) { toast('请先创建班级'); return; }\n"
    "\n"
    "  openModal(isNew ? '新增学生' : '编辑学生',\n"
    "    '<div class=\"form-grid\">' +\n"
    "      formItem('学号', '<input class=\"input\" name=\"sid\" value=\"' + esc(isNew ? '' : s.sid) + '\" placeholder=\"如 326195000x5\">') +\n"
    "      formItem('姓名', '<input class=\"input\" name=\"name\" value=\"' + esc(isNew ? '' : s.name) + '\" placeholder=\"学生姓名\">') +\n"
    "      formItem('班级', '<select class=\"select\" name=\"class_code\">' + classOptions(isNew ? '' : s.class) + '</select>') +\n"
    "      formItem('登录账号', '<input class=\"input\" name=\"account\" value=\"' + esc(isNew ? '' : s.account) + '\" placeholder=\"留空则等于学号\">') +\n"
    "      '<div class=\"form-item full\">' +\n"
    "        formItem('登录密码', '<input class=\"input\" name=\"password\" value=\"\" placeholder=\"' +\n"
    "          (isNew ? '留空默认 123456' : '留空表示不修改密码') + '\">') +\n"
    "      '</div>' +\n"
    "    '</div>',\n"
    "    async () => {\n"
    "      const get = n => $('#modalBody [name=\"' + n + '\"]').value.trim();\n"
    "      const r = await api('/api/student/save', {\n"
    "        id: isNew ? 0 : s.id,\n"
    "        sid: get('sid'),\n"
    "        name: get('name'),\n"
    "        class_code: get('class_code'),\n"
    "        account: get('account'),\n"
    "        password: get('password')\n"
    "      });\n"
    "      if (!r.ok) return false;\n"
    "      await loadAll(true);\n"
    "      toast('已保存');\n"
    "    });\n"
    "}\n"
    "\n"
    "function formItem(label, inputHtml) {\n"
    "  return '<div class=\"form-item\"><label>' + esc(label) + '</label>' + inputHtml + '</div>';\n"
    "}\n"
    "\n"
    "/* ---------------- 老师：课程管理 ---------------- */\n"
    "\n"
    "function renderTeacherCourses() {\n"
    "  const filter = state.courseFilter;\n"
    "  const list = filter ? state.courses.filter(c => c.class === filter) : state.courses;\n"
    "\n"
    "  const filterOptions = '<option value=\"\">全部班级</option>' + state.classes.map(c =>\n"
    "    '<option value=\"' + esc(c.code) + '\"' + (c.code === filter ? ' selected' : '') + '>' + esc(c.code) + '</option>'\n"
    "  ).join('');\n"
    "\n"
    "  const cards = list.map(c => {\n"
    "    const count = state.students.filter(s => s.class === c.class).length;\n"
    "    const entered = state.scores.filter(g => g.course === c.id).length;\n"
    "    return '<div class=\"card course-card\">' +\n"
    "      '<div class=\"course-top\">' +\n"
    "        '<div><div class=\"course-name\">' + esc(c.name) + '</div>' +\n"
    "        '<div class=\"course-meta\">' + esc(c.class) + ' · ' + fmtScore(c.credit) + ' 学分 · ' + DIMENSIONS[c.dimension] + '</div></div>' +\n"
    "        (c.published\n"
    "          ? '<span class=\"badge green\"><i class=\"dot\"></i>已发布</span>'\n"
    "          : '<span class=\"badge amber\"><i class=\"dot\"></i>草稿</span>') +\n"
    "      '</div>' +\n"
    "      '<div class=\"course-meta\">已录入 ' + entered + ' / ' + count + ' 人' +\n"
    "        (c.published && c.publishTime ? ' · ' + esc(c.publishTime) + ' 发布' : '') + '</div>' +\n"
    "      '<div class=\"actions\">' +\n"
    "        '<button class=\"btn soft sm\" data-score=\"' + c.id + '\">录入成绩</button>' +\n"
    "        '<button class=\"btn ghost sm\" data-edit=\"' + c.id + '\">编辑</button>' +\n"
    "        '<button class=\"btn danger sm\" data-del=\"' + c.id + '\">删除</button>' +\n"
    "      '</div>' +\n"
    "    '</div>';\n"
    "  }).join('');\n"
    "\n"
    "  $('#page').innerHTML =\n"
    "    '<div class=\"page-head\"><div><h2>课程管理</h2>' +\n"
    "      '<div class=\"sub\">共 ' + state.courses.length + ' 门课程，成绩按课程发布</div></div>' +\n"
    "      '<div class=\"toolbar\">' +\n"
    "        '<select id=\"courseFilter\" class=\"select\" style=\"min-width:140px\">' + filterOptions + '</select>' +\n"
    "        '<button class=\"btn primary\" id=\"addCourse\">新增课程</button>' +\n"
    "      '</div>' +\n"
    "    '</div>' +\n"
    "    (list.length\n"
    "      ? '<div class=\"grid-2\">' + cards + '</div>'\n"
    "      : emptyCard('暂无课程', state.classes.length ? '点右上角“新增课程”创建' : '请先在“班级管理”里创建班级'));\n"
    "\n"
    "  const flt = $('#courseFilter');\n"
    "  if (flt) flt.addEventListener('change', () => { state.courseFilter = flt.value; renderAll(); });\n"
    "  const add = $('#addCourse');\n"
    "  if (add) add.addEventListener('click', () => openCourseModal(null));\n"
    "\n"
    "  $$('#page [data-edit]').forEach(btn => {\n"
    "    btn.addEventListener('click', () => {\n"
    "      const c = state.courses.find(x => x.id === parseInt(btn.dataset.edit, 10));\n"
    "      if (c) openCourseModal(c);\n"
    "    });\n"
    "  });\n"
    "\n"
    "  $$('#page [data-del]').forEach(btn => {\n"
    "    btn.addEventListener('click', () => {\n"
    "      const c = state.courses.find(x => x.id === parseInt(btn.dataset.del, 10));\n"
    "      if (!c) return;\n"
    "      confirmDialog('删除课程', '删除《' + c.name + '》会同时删除这门课的所有成绩，确定吗？', async () => {\n"
    "        const r = await api('/api/course/delete', { id: c.id });\n"
    "        if (r.ok) { await loadAll(true); toast('课程已删除'); }\n"
    "      }, true);\n"
    "    });\n"
    "  });\n"
    "\n"
    "  $$('#page [data-score]').forEach(btn => {\n"
    "    btn.addEventListener('click', () => {\n"
    "      state.currentCourse = parseInt(btn.dataset.score, 10);\n"
    "      state.tab = 'scores';\n"
    "      state.dirty = false;\n"
    "      renderAll();\n"
    "    });\n"
    "  });\n"
    "}\n"
    "\n"
    "function openCourseModal(c) {\n"
    "  const isNew = !c;\n"
    "  if (!state.classes.length) { toast('请先创建班级'); return; }\n"
    "\n"
    "  openModal(isNew ? '新增课程' : '编辑课程',\n"
    "    '<div class=\"form-grid\">' +\n"
    "      '<div class=\"form-item full\">' + formItem('课程名称',\n"
    "        '<input class=\"input\" name=\"name\" value=\"' + esc(isNew ? '' : c.name) + '\" placeholder=\"如 数据结构\">') + '</div>' +\n"
    "      formItem('所属班级', '<select class=\"select\" name=\"class_code\">' + classOptions(isNew ? '' : c.class) + '</select>') +\n"
    "      formItem('学分', '<input class=\"input\" name=\"credit\" inputmode=\"decimal\" value=\"' +\n"
    "        esc(isNew ? '3' : fmtScore(c.credit)) + '\" placeholder=\"如 3\">') +\n"
    "      '<div class=\"form-item full\">' + formItem('六维能力归属',\n"
    "        '<select class=\"select\" name=\"dimension\">' + DIMENSIONS.map((d, i) =>\n"
    "          '<option value=\"' + i + '\"' + (!isNew && c.dimension === i ? ' selected' : '') + '>' + d + '</option>'\n"
    "        ).join('') + '</select>') + '</div>' +\n"
    "    '</div>',\n"
    "    async () => {\n"
    "      const get = n => $('#modalBody [name=\"' + n + '\"]').value.trim();\n"
    "      const r = await api('/api/course/save', {\n"
    "        id: isNew ? 0 : c.id,\n"
    "        name: get('name'),\n"
    "        class_code: get('class_code'),\n"
    "        credit: get('credit'),\n"
    "        dimension: get('dimension')\n"
    "      });\n"
    "      if (!r.ok) return false;\n"
    "      await loadAll(true);\n"
    "      toast('已保存');\n"
    "    });\n"
    "}\n"
    "\n"
    "/* ---------------- 老师：班级管理 ---------------- */\n"
    "\n"
    "function renderTeacherClasses() {\n"
    "  const cards = state.classes.map(c => {\n"
    "    const students = state.students.filter(s => s.class === c.code).length;\n"
    "    const courses = state.courses.filter(k => k.class === c.code).length;\n"
    "    return '<div class=\"card course-card\">' +\n"
    "      '<div class=\"course-top\"><div>' +\n"
    "        '<div class=\"course-name\">' + esc(c.code) + '</div>' +\n"
    "        '<div class=\"course-meta\">' + esc(c.name) + '</div>' +\n"
    "      '</div><span class=\"badge blue\">班级</span></div>' +\n"
    "      '<div class=\"course-meta\">' + students + ' 位学生 · ' + courses + ' 门课程</div>' +\n"
    "      '<div class=\"actions\">' +\n"
    "        '<button class=\"btn ghost sm\" data-edit=\"' + c.id + '\">编辑</button>' +\n"
    "        '<button class=\"btn danger sm\" data-del=\"' + c.id + '\">删除</button>' +\n"
    "      '</div>' +\n"
    "    '</div>';\n"
    "  }).join('');\n"
    "\n"
    "  $('#page').innerHTML =\n"
    "    '<div class=\"page-head\"><div><h2>班级管理</h2>' +\n"
    "      '<div class=\"sub\">班级代号是学生和课程之间的关联键，改名会自动同步</div></div>' +\n"
    "      '<button class=\"btn primary\" id=\"addClass\">新增班级</button>' +\n"
    "    '</div>' +\n"
    "    (state.classes.length\n"
    "      ? '<div class=\"grid-2\">' + cards + '</div>'\n"
    "      : emptyCard('暂无班级', '先创建一个班级，例如 物联263'));\n"
    "\n"
    "  const add = $('#addClass');\n"
    "  if (add) add.addEventListener('click', () => openClassModal(null));\n"
    "\n"
    "  $$('#page [data-edit]').forEach(btn => {\n"
    "    btn.addEventListener('click', () => {\n"
    "      const c = state.classes.find(x => x.id === parseInt(btn.dataset.edit, 10));\n"
    "      if (c) openClassModal(c);\n"
    "    });\n"
    "  });\n"
    "\n"
    "  $$('#page [data-del]').forEach(btn => {\n"
    "    btn.addEventListener('click', () => {\n"
    "      const c = state.classes.find(x => x.id === parseInt(btn.dataset.del, 10));\n"
    "      if (!c) return;\n"
    "      confirmDialog('删除班级', '确定删除班级 ' + c.code + ' 吗？有学生或课程时无法删除。', async () => {\n"
    "        const r = await api('/api/class/delete', { id: c.id });\n"
    "        if (r.ok) { await loadAll(true); toast('班级已删除'); }\n"
    "      }, true);\n"
    "    });\n"
    "  });\n"
    "}\n"
    "\n"
    "function openClassModal(c) {\n"
    "  const isNew = !c;\n"
    "  openModal(isNew ? '新增班级' : '编辑班级',\n"
    "    '<div class=\"form-grid\">' +\n"
    "      formItem('班级代号', '<input class=\"input\" name=\"code\" value=\"' + esc(isNew ? '' : c.code) + '\" placeholder=\"如 物联263\">') +\n"
    "      '<div class=\"form-item full\">' + formItem('班级名称',\n"
    "        '<input class=\"input\" name=\"name\" value=\"' + esc(isNew ? '' : c.name) + '\" placeholder=\"如 物联网工程263班\">') + '</div>' +\n"
    "    '</div>',\n"
    "    async () => {\n"
    "      const get = n => $('#modalBody [name=\"' + n + '\"]').value.trim();\n"
    "      const r = await api('/api/class/save', {\n"
    "        id: isNew ? 0 : c.id,\n"
    "        code: get('code'),\n"
    "        name: get('name')\n"
    "      });\n"
    "      if (!r.ok) return false;\n"
    "      await loadAll(true);\n"
    "      toast('已保存');\n"
    "    });\n"
    "}\n"
    "\n"
    "/* ---------------- 公告（老师可发，学生只看） ---------------- */\n"
    "\n"
    "function renderAnnounces(editable) {\n"
    "  const list = state.announces.slice().sort((a, b) => b.id - a.id).map(a =>\n"
    "    '<div class=\"notice\"><div class=\"notice-row\">' +\n"
    "      '<div><h4>' + esc(a.title) + '</h4>' +\n"
    "      '<p>' + esc(a.content) + '</p>' +\n"
    "      '<time>' + esc(a.time) + '</time></div>' +\n"
    "      (editable ? '<button class=\"btn danger sm\" data-del=\"' + a.id + '\">删除</button>' : '') +\n"
    "    '</div></div>'\n"
    "  ).join('');\n"
    "\n"
    "  const form = editable\n"
    "    ? '<div class=\"card\" style=\"margin-bottom:14px\">' +\n"
    "        '<div class=\"form-grid\">' +\n"
    "          '<div class=\"form-item full\">' + formItem('公告标题',\n"
    "            '<input class=\"input\" id=\"annTitle\" maxlength=\"60\" placeholder=\"例如：期末考试安排\">') + '</div>' +\n"
    "          '<div class=\"form-item full\">' + formItem('公告内容',\n"
    "            '<textarea class=\"textarea\" id=\"annContent\" maxlength=\"300\" placeholder=\"写给同学们的通知…\"></textarea>') + '</div>' +\n"
    "        '</div>' +\n"
    "        '<div class=\"actions\" style=\"justify-content:flex-end;margin-top:14px\">' +\n"
    "          '<button class=\"btn primary\" id=\"publishAnn\">发布公告</button>' +\n"
    "        '</div>' +\n"
    "      '</div>'\n"
    "    : '';\n"
    "\n"
    "  $('#page').innerHTML =\n"
    "    '<div class=\"page-head\"><div><h2>公告</h2>' +\n"
    "      '<div class=\"sub\">' + (editable ? '发布后所有学生都能看到' : '来自曹老师的通知') + '</div></div></div>' +\n"
    "    form +\n"
    "    (state.announces.length ? list : emptyCard('暂无公告', editable ? '在上方写第一条公告吧' : '老师还没有发布公告'));\n"
    "\n"
    "  if (!editable) return;\n"
    "\n"
    "  $('#annTitle').addEventListener('input', () => { state.dirty = true; });\n"
    "  $('#annContent').addEventListener('input', () => { state.dirty = true; });\n"
    "\n"
    "  $('#publishAnn').addEventListener('click', async () => {\n"
    "    const title = $('#annTitle').value.trim();\n"
    "    const content = $('#annContent').value.trim();\n"
    "    if (!title) { toast('请填写公告标题'); return; }\n"
    "    const r = await api('/api/announce/save', { id: 0, title, content });\n"
    "    if (r.ok) {\n"
    "      state.dirty = false;\n"
    "      await loadAll(true);\n"
    "      toast('公告已发布');\n"
    "    }\n"
    "  });\n"
    "\n"
    "  $$('#page [data-del]').forEach(btn => {\n"
    "    btn.addEventListener('click', () => {\n"
    "      const id = parseInt(btn.dataset.del, 10);\n"
    "      confirmDialog('删除公告', '删除后学生将看不到这条公告，确定吗？', async () => {\n"
    "        const r = await api('/api/announce/delete', { id });\n"
    "        if (r.ok) { await loadAll(true); toast('已删除'); }\n"
    "      }, true);\n"
    "    });\n"
    "  });\n"
    "}\n"
    "\n"
    "/* ---------------- 账号设置 ---------------- */\n"
    "\n"
    "function renderSettings() {\n"
    "  const isTeacher = state.me.role === 'teacher';\n"
    "  $('#page').innerHTML =\n"
    "    '<div class=\"page-head\"><div><h2>账号设置</h2>' +\n"
    "      '<div class=\"sub\">修改自己的登录密码</div></div></div>' +\n"
    "    '<div class=\"card\" style=\"max-width:520px\">' +\n"
    "      '<div class=\"form-grid\">' +\n"
    "        '<div class=\"form-item\">' + formItem('身份', '<input class=\"input\" disabled value=\"' +\n"
    "          (isTeacher ? '老师' : '学生') + '\">') + '</div>' +\n"
    "        '<div class=\"form-item\">' + formItem('姓名', '<input class=\"input\" disabled value=\"' + esc(state.me.name) + '\">') + '</div>' +\n"
    "        '<div class=\"form-item\">' + formItem('账号', '<input class=\"input\" disabled value=\"' + esc(state.me.account) + '\">') + '</div>' +\n"
    "        '<div class=\"form-item\">' + formItem(isTeacher ? '管理范围' : '学号',\n"
    "          '<input class=\"input\" disabled value=\"' + esc(isTeacher ? '全部班级' : state.me.sid) + '\">') + '</div>' +\n"
    "        '<div class=\"form-item full\">' + formItem('原密码',\n"
    "          '<input class=\"input\" type=\"password\" id=\"oldPwd\" placeholder=\"请输入原密码\">') + '</div>' +\n"
    "        '<div class=\"form-item full\">' + formItem('新密码',\n"
    "          '<input class=\"input\" type=\"password\" id=\"newPwd\" placeholder=\"至少 4 位\">') + '</div>' +\n"
    "      '</div>' +\n"
    "      '<div class=\"actions\" style=\"justify-content:flex-end;margin-top:16px\">' +\n"
    "        '<button class=\"btn primary\" id=\"changePwd\">修改密码</button>' +\n"
    "      '</div>' +\n"
    "    '</div>';\n"
    "\n"
    "  $('#changePwd').addEventListener('click', async () => {\n"
    "    const oldPwd = $('#oldPwd').value;\n"
    "    const newPwd = $('#newPwd').value;\n"
    "    if (!oldPwd || !newPwd) { toast('请填写原密码和新密码'); return; }\n"
    "    const r = await api('/api/password', { old: oldPwd, new: newPwd });\n"
    "    if (r.ok) {\n"
    "      $('#oldPwd').value = '';\n"
    "      $('#newPwd').value = '';\n"
    "      toast('密码已修改');\n"
    "    }\n"
    "  });\n"
    "}\n"
    "\n"
    "/* ---------------- 学生：我的成绩 ---------------- */\n"
    "\n"
    "function renderStudentScores() {\n"
    "  const rows = state.courses.map(c => {\n"
    "    const g = state.scores.find(x => x.course === c.id);\n"
    "    return {\n"
    "      course: c,\n"
    "      score: g ? g.score : null,\n"
    "      time: g ? g.updated : '',\n"
    "      comment: g ? (g.comment || '') : '',\n"
    "      analysis: state.analysis.find(a => a.course === c.id) || null\n"
    "    };\n"
    "  });\n"
    "\n"
    "  const graded = rows.filter(r => r.score !== null);\n"
    "  const totalCredit = graded.reduce((a, r) => a + r.course.credit, 0);\n"
    "  const avg = totalCredit\n"
    "    ? graded.reduce((a, r) => a + r.score * r.course.credit, 0) / totalCredit : 0;\n"
    "  const gpa = totalCredit\n"
    "    ? graded.reduce((a, r) => a + scoreGpa(r.score) * r.course.credit, 0) / totalCredit : 0;\n"
    "  const passCount = graded.filter(r => r.score >= 60).length;\n"
    "  const deg = Math.max(0, Math.min(100, avg)) * 3.6;\n"
    "  const summary = state.summary || { rank: 0, classSize: 0, classAvg: 0 };\n"
    "\n"
    "  const dimStats = DIMENSIONS.map((name, dim) => {\n"
    "    const selected = graded.filter(r => r.course.dimension === dim);\n"
    "    const stats = selected.map(r => r.analysis).filter(Boolean);\n"
    "    return {\n"
    "      name,\n"
    "      own: selected.length ? average(selected.map(r => r.score)) : 0,\n"
    "      classAvg: stats.length ? average(stats.map(a => a.avg)) : 0\n"
    "    };\n"
    "  }).filter(d => d.own > 0);\n"
    "  const best = dimStats.slice().sort((a, b) => b.own - a.own)[0];\n"
    "  const weakest = dimStats.slice().sort((a, b) => a.own - b.own)[0];\n"
    "\n"
    "  const sorted = rows.slice().sort((a, b) => {\n"
    "    if ((a.score === null) !== (b.score === null)) return a.score === null ? 1 : -1;\n"
    "    return a.course.id - b.course.id;\n"
    "  });\n"
    "\n"
    "  const cards = sorted.map(r => {\n"
    "    const c = r.course;\n"
    "    let numHtml, meta, width = 0, fail = false, extra = '', commentHtml = '';\n"
    "\n"
    "    if (r.score !== null) {\n"
    "      const a = r.analysis;\n"
    "      const diff = a ? r.score - a.avg : 0;\n"
    "      fail = r.score < 60;\n"
    "      numHtml = '<div class=\"score-result\"><div class=\"num ' + (fail ? 'fail' : 'pass') + '\">' + fmtScore(r.score) + '</div>' +\n"
    "        '<span class=\"grade-tag\">' + gradeLabel(r.score) + '</span></div>';\n"
    "      meta = DIMENSIONS[c.dimension] + ' · ' + fmtScore(c.credit) + ' 学分 · ' + (r.time || '已发布');\n"
    "      width = Math.max(0, Math.min(100, r.score));\n"
    "      if (a) {\n"
    "        extra = '<div class=\"compare-row\">' +\n"
    "          '<span>班级均分 <b>' + fmtScore(a.avg) + '</b></span>' +\n"
    "          '<span class=\"' + (diff >= 0 ? 'up' : 'down') + '\">' + (diff >= 0 ? '高于' : '低于') + '均分 ' + fmtScore(Math.abs(diff)) + '</span>' +\n"
    "          (a.rank ? '<span>班级第 <b>' + a.rank + '</b> / ' + a.count + '</span>' : '') + '</div>';\n"
    "      }\n"
    "      if (r.comment) commentHtml = '<div class=\"teacher-comment\"><b>曹老师评语</b>' + esc(r.comment) + '</div>';\n"
    "    } else if (c.published) {\n"
    "      numHtml = '<div class=\"num none\">未录入</div>';\n"
    "      meta = '已发布 · 暂无你的成绩记录';\n"
    "    } else {\n"
    "      numHtml = '<div class=\"num none\">待发布</div>';\n"
    "      meta = DIMENSIONS[c.dimension] + ' · 老师还未发布 · ' + fmtScore(c.credit) + ' 学分';\n"
    "    }\n"
    "\n"
    "    return '<div class=\"score-card rich\"><div class=\"score-main\">' +\n"
    "      '<div class=\"info\">' +\n"
    "        '<div class=\"name\">' + esc(c.name) + '</div>' +\n"
    "        '<div class=\"meta\">' + esc(meta) + '</div>' +\n"
    "        '<div class=\"bar\"><i class=\"' + (fail ? 'fail' : '') + '\" style=\"width:' + width + '%\"></i></div>' +\n"
    "      '</div>' + numHtml + '</div>' + extra + commentHtml + '</div>';\n"
    "  }).join('');\n"
    "\n"
    "  const insight = best\n"
    "    ? '<div class=\"insight-list\">' +\n"
    "      '<div><span class=\"insight-label good\">优势能力</span><b>' + best.name + '</b><p>当前维度得分 ' + fmtScore(best.own) + '，是你最突出的能力。</p></div>' +\n"
    "      '<div><span class=\"insight-label focus\">提升重点</span><b>' + weakest.name + '</b><p>当前维度得分 ' + fmtScore(weakest.own) + '，建议优先复习相关课程。</p></div>' +\n"
    "      '<div><span class=\"insight-label\">班级对比</span><b>' + (avg >= summary.classAvg ? '高于班级平均' : '继续加油') + '</b><p>你的加权均分 ' + fmtScore(avg) + '，班级均分 ' + fmtScore(summary.classAvg) + '。</p></div>' +\n"
    "      '</div>'\n"
    "    : '<div class=\"empty\">老师发布成绩后，这里会生成你的六维能力画像</div>';\n"
    "\n"
    "  $('#page').innerHTML =\n"
    "    '<div class=\"page-head\"><div><h2>我的成绩单</h2>' +\n"
    "      '<div class=\"sub\">' + esc(state.me.class) + ' · 六维能力与班级对比</div></div>' +\n"
    "      '<button class=\"btn ghost no-print\" id=\"printReport\">打印 / 保存 PDF</button></div>' +\n"
    "\n"
    "    '<div class=\"hero report-hero\">' +\n"
    "      '<div class=\"ring\" style=\"background:conic-gradient(#fff ' + deg + 'deg, rgba(255,255,255,.22) ' + deg + 'deg)\">' +\n"
    "        '<div class=\"ring-text\"><strong>' + (graded.length ? fmtScore(avg) : '--') + '</strong><span>加权平均分</span></div>' +\n"
    "      '</div>' +\n"
    "      '<div class=\"hero-info\">' +\n"
    "        '<div class=\"hero-title\"><h2>' + esc(state.me.name) + '</h2>' +\n"
    "          (summary.rank === 1 ? '<span class=\"champion-badge\">班级领跑</span>' : '') + '</div>' +\n"
    "        '<p>学号 ' + esc(state.me.sid) + ' · ' + esc(state.me.class) + '</p>' +\n"
    "        '<div class=\"hero-chips\">' +\n"
    "          '<div><span>班级排名</span><strong>' + (summary.rank ? summary.rank + ' / ' + summary.classSize : '—') + '</strong></div>' +\n"
    "          '<div><span>GPA</span><strong>' + (graded.length ? gpa.toFixed(2) : '—') + '</strong></div>' +\n"
    "          '<div><span>已修学分</span><strong>' + fmtScore(totalCredit) + '</strong></div>' +\n"
    "          '<div><span>及格科目</span><strong>' + passCount + ' / ' + graded.length + '</strong></div>' +\n"
    "        '</div>' +\n"
    "      '</div>' +\n"
    "    '</div>' +\n"
    "\n"
    "    '<div class=\"analysis-grid\">' +\n"
    "      '<div class=\"card radar-card\"><div class=\"card-title\">六维能力雷达 <span>个人 vs 班级平均</span></div>' +\n"
    "        radarSvg(rows) +\n"
    "        '<div class=\"radar-legend\"><span><i class=\"own\"></i>我的能力</span><span><i class=\"class\"></i>班级平均</span></div></div>' +\n"
    "      '<div class=\"card\"><div class=\"card-title\">学习画像 <span>根据已发布成绩生成</span></div>' + insight + '</div>' +\n"
    "    '</div>' +\n"
    "\n"
    "    '<div class=\"section-title\">各科成绩 <span>含班级均分、排名和老师评语</span></div>' +\n"
    "    (state.courses.length ? cards : emptyCard('还没有课程', '老师创建课程后会显示在这里')) +\n"
    "    '<div class=\"report-footer\">学生成绩管理系统 · 数据由曹老师发布 · 打印时间 ' + new Date().toLocaleString() + '</div>';\n"
    "\n"
    "  $('#printReport').addEventListener('click', () => window.print());\n"
    "}\n"
    "\n"
    "/* ---------------- 定时同步 ---------------- */\n"
    "\n"
    "async function checkVersion() {\n"
    "  if (!state.me || document.hidden) return;\n"
    "  try {\n"
    "    const res = await fetch('/api/version');\n"
    "    if (res.status === 401) return;\n"
    "    const r = await res.json();\n"
    "    if (!r.ok) return;\n"
    "\n"
    "    if (r.version !== state.version) {\n"
    "      if (state.dirty) {\n"
    "        $('#syncBar').hidden = false;\n"
    "      } else {\n"
    "        const role = state.me.role;\n"
    "        await loadAll(true);\n"
    "        toast(role === 'student' ? '成绩或公告已更新' : '数据已同步');\n"
    "      }\n"
    "    } else {\n"
    "      $('#syncBar').hidden = true;\n"
    "    }\n"
    "  } catch (e) {\n"
    "    /* 网络抖动时忽略 */\n"
    "  }\n"
    "}\n"
    "\n"
    "setInterval(checkVersion, 3000);\n"
    "\n"
    "/* ---------------- 启动 ---------------- */\n"
    "\n"
    "(async function start() {\n"
    "  try {\n"
    "    const res = await fetch('/api/bootstrap');\n"
    "    if (res.status === 401) return; /* 未登录，停留在登录页 */\n"
    "    const r = await res.json();\n"
    "    if (r.ok) {\n"
    "      applyData(r);\n"
    "      showApp();\n"
    "    }\n"
    "  } catch (e) {\n"
    "    /* 服务器刚启动时忽略 */\n"
    "  }\n"
    "})();\n"
    "\n"
    ;

static const char WEB_MANIFEST[] =
    "{\n"
    "  \"name\": \"学生成绩管理系统\",\n"
    "  \"short_name\": \"成绩管理\",\n"
    "  \"description\": \"曹老师的班级成绩发布工具，老师发布，学生实时查看\",\n"
    "  \"start_url\": \"/\",\n"
    "  \"display\": \"standalone\",\n"
    "  \"orientation\": \"portrait\",\n"
    "  \"background_color\": \"#f4f6fb\",\n"
    "  \"theme_color\": \"#4f46e5\",\n"
    "  \"icons\": [\n"
    "    {\n"
    "      \"src\": \"icon.svg\",\n"
    "      \"sizes\": \"any\",\n"
    "      \"type\": \"image/svg+xml\",\n"
    "      \"purpose\": \"any\"\n"
    "    }\n"
    "  ]\n"
    "}\n"
    "\n"
    ;

static const char WEB_ICON_SVG[] =
    "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 192 192\">\n"
    "  <defs>\n"
    "    <linearGradient id=\"g\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\">\n"
    "      <stop offset=\"0\" stop-color=\"#4f46e5\"/>\n"
    "      <stop offset=\"1\" stop-color=\"#0ea5e9\"/>\n"
    "    </linearGradient>\n"
    "  </defs>\n"
    "  <rect width=\"192\" height=\"192\" rx=\"44\" fill=\"url(#g)\"/>\n"
    "  <text x=\"96\" y=\"128\" font-size=\"100\" font-weight=\"700\" text-anchor=\"middle\"\n"
    "        font-family=\"PingFang SC, Microsoft YaHei, sans-serif\" fill=\"#ffffff\">成</text>\n"
    "</svg>\n"
    "\n"
    ;

/* ==================== 五、HTTP 协议实现（原 http.c） ==================== */


#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
#else
  #include <sys/socket.h>
  #include <unistd.h>
#endif

/* ---------- 小工具 ---------- */

static int send_all(int fd, const char *data, int len)
{
    int sent = 0;
    while (sent < len) {
        int n = (int)send(fd, data + sent, len - sent, 0);
        if (n <= 0) return 0;
        sent += n;
    }
    return 1;
}

/* 忽略大小写比较前缀 */
static int starts_with_ci(const char *s, const char *prefix)
{
    while (*prefix) {
        char a = *s++;
        char b = *prefix++;
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (a != b) return 0;
    }
    return 1;
}

/* 数字转字符串（不做复杂格式化） */
static void copy_value(const char *src, char *dst, int cap, int maxlen)
{
    int i = 0;
    if (cap <= 0) return;
    while (src[i] && src[i] != '\r' && src[i] != '\n' && i < maxlen && i < cap - 1) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

/* 在一段文本里按行查找头部字段，返回字段值的起始位置 */
static const char *find_header(const char *raw, const char *name)
{
    const char *line = raw;
    int namelen = (int)strlen(name);
    while (*line) {
        const char *end = strstr(line, "\r\n");
        if (!end) end = line + strlen(line);
        if (starts_with_ci(line, name)) {
            const char *v = line + namelen;
            while (*v == ' ' || *v == ':') v++;
            return v;
        }
        if (*end == '\0') break;
        line = end + 2;
        if (line[0] == '\r' && line[1] == '\n') break; /* 头部结束 */
    }
    return NULL;
}

/* ---------- 请求解析 ---------- */

int http_recv_request(int fd, HttpRequest *req)
{
    static char raw[HTTP_MAX_BODY + 16384];
    int rawlen = 0;
    int header_end = -1;
    char *first_line;
    char *sp1;
    char *sp2;
    const char *cl;
    const char *cookie;
    int content_length = 0;

    memset(req, 0, sizeof(*req));

    /* 1. 先读到空行为止（HTTP 头部结束标志 \r\n\r\n） */
    while (rawlen < (int)sizeof(raw) - 1) {
        int n = (int)recv(fd, raw + rawlen, (int)sizeof(raw) - 1 - rawlen, 0);
        char *p;
        if (n <= 0) return 0;
        rawlen += n;
        raw[rawlen] = '\0';
        p = strstr(raw, "\r\n\r\n");
        if (p) {
            header_end = (int)(p - raw) + 4;
            break;
        }
    }
    if (header_end < 0) return 0;

    /* 2. 先读头部字段（必须在第一行被改写之前，否则第一行的 \0 会截断查找） */
    cl = find_header(raw, "Content-Length");
    if (cl) content_length = atoi(cl);
    if (content_length < 0) content_length = 0;
    if (content_length > HTTP_MAX_BODY - 1) content_length = HTTP_MAX_BODY - 1;

    cookie = find_header(raw, "Cookie");
    if (cookie) {
        const char *p = strstr(cookie, "sid=");
        if (p) {
            p += 4;
            {
                int i = 0;
                while (*p && *p != ';' && *p != '\r' && *p != '\n' &&
                       i < (int)sizeof(req->sid) - 1) {
                    req->sid[i++] = *p++;
                }
                req->sid[i] = '\0';
            }
        }
    }

    /* 3. 解析第一行：POST /api/login HTTP/1.1 */
    first_line = raw;
    sp1 = strchr(first_line, ' ');
    if (!sp1) return 0;
    *sp1 = '\0';
    copy_value(first_line, req->method, sizeof(req->method), 7);

    sp2 = strchr(sp1 + 1, ' ');
    if (!sp2) return 0;
    *sp2 = '\0';
    {
        char *q = strchr(sp1 + 1, '?');
        if (q) {
            *q = '\0';
            copy_value(q + 1, req->query, sizeof(req->query), (int)sizeof(req->query) - 1);
        }
        copy_value(sp1 + 1, req->path, sizeof(req->path), (int)sizeof(req->path) - 1);
        url_decode(req->path, req->path, sizeof(req->path));
    }

    /* 4. 把正文读完 */
    {
        int have = rawlen - header_end;
        if (have > content_length) have = content_length;
        if (have > 0) memcpy(req->body, raw + header_end, have);
        req->body_len = have;

        while (req->body_len < content_length) {
            int n = (int)recv(fd, req->body + req->body_len,
                              content_length - req->body_len, 0);
            if (n <= 0) break;
            req->body_len += n;
        }
        req->body[req->body_len] = '\0';
    }

    return 1;
}

/* ---------- 响应 ---------- */

static const char *status_text(int code)
{
    switch (code) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 500: return "Internal Server Error";
    default:  return "OK";
    }
}

void http_respond(int fd, int status, const char *ctype,
                  const char *body, int body_len, const char *extra_header)
{
    char header[1024];
    int n = snprintf(header, sizeof(header),
                     "HTTP/1.1 %d %s\r\n"
                     "Content-Type: %s\r\n"
                     "Content-Length: %d\r\n"
                     "Cache-Control: no-store\r\n"
                     "Connection: close\r\n"
                     "%s"
                     "\r\n",
                     status, status_text(status), ctype, body_len,
                     extra_header ? extra_header : "");
    if (n < 0) return;
    if (!send_all(fd, header, n)) return;
    if (body_len > 0) send_all(fd, body, body_len);
}

void http_respond_text(int fd, int status, const char *msg)
{
    http_respond(fd, status, "text/plain; charset=utf-8", msg, (int)strlen(msg), NULL);
}

/* ---------- 编码 / 解码 ---------- */

static int hex_val(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int url_decode(const char *src, char *dst, int cap)
{
    int i = 0;
    if (cap <= 0) return 0;
    while (*src && i < cap - 1) {
        if (src[0] == '%' && src[1] && src[2]) {
            int hi = hex_val(src[1]);
            int lo = hex_val(src[2]);
            if (hi >= 0 && lo >= 0) {
                dst[i++] = (char)(hi * 16 + lo);
                src += 3;
                continue;
            }
        }
        if (*src == '+') {
            dst[i++] = ' ';
            src++;
            continue;
        }
        dst[i++] = *src++;
    }
    dst[i] = '\0';
    return i;
}

int form_get(const char *body, const char *key, char *out, int cap)
{
    const char *p = body;
    int keylen = (int)strlen(key);

    if (cap <= 0) return 0;
    out[0] = '\0';
    if (!body) return 0;

    while (*p) {
        const char *pair_end = strchr(p, '&');
        const char *eq = strchr(p, '=');
        int pair_len = pair_end ? (int)(pair_end - p) : (int)strlen(p);

        if (eq && eq < p + pair_len) {
            int klen = (int)(eq - p);
            if (klen == keylen && strncmp(p, key, keylen) == 0) {
                char tmp[32768]; /* 单个字段最长 32KB，足够放整班成绩和评语 */
                int vlen = pair_len - klen - 1;
                if (vlen > (int)sizeof(tmp) - 1) vlen = (int)sizeof(tmp) - 1;
                if (vlen > 0) memcpy(tmp, eq + 1, vlen);
                tmp[vlen] = '\0';
                url_decode(tmp, out, cap);
                return 1;
            }
        }
        if (!pair_end) break;
        p = pair_end + 1;
    }
    return 0;
}

void json_escape(const char *src, char *dst, int cap)
{
    int i = 0;
    if (cap <= 0) return;
    while (*src && i < cap - 8) {
        unsigned char c = (unsigned char)*src++;
        if (c == '"' || c == '\\') {
            dst[i++] = '\\';
            dst[i++] = (char)c;
        } else if (c == '\n') {
            dst[i++] = '\\';
            dst[i++] = 'n';
        } else if (c == '\r') {
            dst[i++] = '\\';
            dst[i++] = 'r';
        } else if (c == '\t') {
            dst[i++] = '\\';
            dst[i++] = 't';
        } else if (c < 0x20) {
            i += sprintf(dst + i, "\\u%04x", c);
        } else {
            dst[i++] = (char)c;
        }
    }
    dst[i] = '\0';
}

/* ==================== 六、数据层实现（原 db.c） ==================== */


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
  #include <direct.h>
  #define MAKE_DIR(p) _mkdir(p)
#else
  #include <sys/stat.h>
  #define MAKE_DIR(p) mkdir(p, 0755)
#endif

Teacher   g_teacher;

ClassInfo g_classes[MAX_CLASSES];
int       g_class_count = 0;

Course    g_courses[MAX_COURSES];
int       g_course_count = 0;

Student   g_students[MAX_STUDENTS];
int       g_student_count = 0;

Score     g_scores[MAX_SCORES];
int       g_score_count = 0;

Announce  g_announces[MAX_ANNOUNCES];
int       g_announce_count = 0;

/* 数据版本号，只存在内存里，每次启动从 1 开始 */
static int g_version = 1;

int db_version(void)
{
    return g_version;
}

void db_bump(void)
{
    g_version++;
    db_save();
}

const char *now_str(char *buf, int cap)
{
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    strftime(buf, cap, "%Y-%m-%d %H:%M", tm);
    return buf;
}

/* ---------- 查找 ---------- */

Student *db_find_student_by_account(const char *account)
{
    int i;
    for (i = 0; i < g_student_count; i++)
        if (strcmp(g_students[i].account, account) == 0) return &g_students[i];
    return NULL;
}

Student *db_find_student_by_sid(const char *sid)
{
    int i;
    for (i = 0; i < g_student_count; i++)
        if (strcmp(g_students[i].sid, sid) == 0) return &g_students[i];
    return NULL;
}

Student *db_find_student_by_id(int id)
{
    int i;
    for (i = 0; i < g_student_count; i++)
        if (g_students[i].id == id) return &g_students[i];
    return NULL;
}

Course *db_find_course(int id)
{
    int i;
    for (i = 0; i < g_course_count; i++)
        if (g_courses[i].id == id) return &g_courses[i];
    return NULL;
}

ClassInfo *db_find_class(const char *code)
{
    int i;
    for (i = 0; i < g_class_count; i++)
        if (strcmp(g_classes[i].code, code) == 0) return &g_classes[i];
    return NULL;
}

Score *db_find_score(int course_id, const char *sid)
{
    int i;
    for (i = 0; i < g_score_count; i++)
        if (g_scores[i].course_id == course_id &&
            strcmp(g_scores[i].sid, sid) == 0) return &g_scores[i];
    return NULL;
}

/* ---------- id 分配 ---------- */

int db_next_class_id(void)
{
    int i, max = 0;
    for (i = 0; i < g_class_count; i++)
        if (g_classes[i].id > max) max = g_classes[i].id;
    return max + 1;
}

int db_next_course_id(void)
{
    int i, max = 0;
    for (i = 0; i < g_course_count; i++)
        if (g_courses[i].id > max) max = g_courses[i].id;
    return max + 1;
}

int db_next_student_id(void)
{
    int i, max = 0;
    for (i = 0; i < g_student_count; i++)
        if (g_students[i].id > max) max = g_students[i].id;
    return max + 1;
}

int db_next_announce_id(void)
{
    int i, max = 0;
    for (i = 0; i < g_announce_count; i++)
        if (g_announces[i].id > max) max = g_announces[i].id;
    return max + 1;
}

/* ---------- 保存 ---------- */

int db_save(void)
{
    FILE *fp;
    int i;

    MAKE_DIR("data"); /* 目录已存在时返回值可忽略 */
    fp = fopen(DB_FILE, "wb");
    if (!fp) return 0;

    fprintf(fp, "T\t%s\t%s\t%s\n", g_teacher.account, g_teacher.password, g_teacher.name);

    for (i = 0; i < g_class_count; i++)
        fprintf(fp, "C\t%d\t%s\t%s\n",
                g_classes[i].id, g_classes[i].code, g_classes[i].name);

    for (i = 0; i < g_course_count; i++)
        fprintf(fp, "K\t%d\t%s\t%s\t%.2f\t%d\t%s\t%d\n",
                g_courses[i].id, g_courses[i].name, g_courses[i].class_code,
                g_courses[i].credit, g_courses[i].published, g_courses[i].publish_time,
                g_courses[i].dimension);

    for (i = 0; i < g_student_count; i++)
        fprintf(fp, "S\t%d\t%s\t%s\t%s\t%s\t%s\n",
                g_students[i].id, g_students[i].sid, g_students[i].name,
                g_students[i].class_code, g_students[i].account, g_students[i].password);

    for (i = 0; i < g_score_count; i++)
        fprintf(fp, "G\t%d\t%s\t%.2f\t%d\t%s\t%s\n",
                g_scores[i].course_id, g_scores[i].sid, g_scores[i].score,
                g_scores[i].published, g_scores[i].updated, g_scores[i].comment);

    for (i = 0; i < g_announce_count; i++)
        fprintf(fp, "A\t%d\t%s\t%s\t%s\n",
                g_announces[i].id, g_announces[i].title,
                g_announces[i].content, g_announces[i].time);

    fclose(fp);
    return 1;
}

/* ---------- 初始数据 ---------- */

static void seed_data(void)
{
    char t[24];
    int i;
    /* 6 门课 x 4 位学生：每人的强项不同，分数全部 90 以上 */
    static const double all_scores[6][4] = {
        { 99, 92, 96, 93 }, /* 数据结构 */
        { 93, 99, 92, 93 }, /* 嵌入式系统 */
        { 93, 93, 91, 96 }, /* 通信原理 */
        { 93, 92, 93, 99 }, /* 物联网工程实践 */
        { 97, 91, 99, 94 }, /* C语言程序设计 */
        { 94, 96, 92, 93 }  /* 物联网操作系统 */
    };
    static const char *all_comments[6][4] = {
        { "算法思维突出，思路清晰", "基础扎实，稳步提升", "算法实现能力强", "算法基础扎实" },
        { "实验任务完成良好", "硬件调试能力突出", "接线规范，动手能力强", "实验完成质量高" },
        { "通信原理掌握扎实", "课堂表现积极", "基本概念掌握良好", "通信协议理解深入" },
        { "项目完成度高", "文档规范，演示流畅", "项目功能完整", "创新方案设计出色" },
        { "算法与编程双强", "语法掌握扎实", "编程能力突出，代码规范", "函数运用熟练" },
        { "任务调度理解到位", "系统移植能力突出", "同步机制理解良好", "内核机制理解较好" }
    };

    now_str(t, sizeof(t));

    strcpy(g_teacher.account, "cao");
    strcpy(g_teacher.password, "123456");
    strcpy(g_teacher.name, "曹老师");

    g_class_count = 1;
    g_classes[0].id = 1;
    strcpy(g_classes[0].code, "物联263");
    strcpy(g_classes[0].name, "物联网工程263班");

    g_course_count = 6;
    g_courses[0].id = 1;
    strcpy(g_courses[0].name, "数据结构");
    strcpy(g_courses[0].class_code, "物联263");
    g_courses[0].credit = 3.0;
    g_courses[0].dimension = 1; /* 算法思维 */
    g_courses[0].published = 0;
    g_courses[0].publish_time[0] = '\0';

    g_courses[1].id = 2;
    strcpy(g_courses[1].name, "嵌入式系统");
    strcpy(g_courses[1].class_code, "物联263");
    g_courses[1].credit = 3.0;
    g_courses[1].dimension = 2; /* 硬件实践 */
    g_courses[1].published = 0;
    g_courses[1].publish_time[0] = '\0';

    g_courses[2].id = 3;
    strcpy(g_courses[2].name, "通信原理");
    strcpy(g_courses[2].class_code, "物联263");
    g_courses[2].credit = 2.5;
    g_courses[2].dimension = 3; /* 网络通信 */
    g_courses[2].published = 0;
    g_courses[2].publish_time[0] = '\0';

    g_courses[3].id = 4;
    strcpy(g_courses[3].name, "物联网工程实践");
    strcpy(g_courses[3].class_code, "物联263");
    g_courses[3].credit = 2.0;
    g_courses[3].dimension = 5; /* 创新实践 */
    g_courses[3].published = 0;
    g_courses[3].publish_time[0] = '\0';

    g_courses[4].id = 5;
    strcpy(g_courses[4].name, "C语言程序设计");
    strcpy(g_courses[4].class_code, "物联263");
    g_courses[4].credit = 3.0;
    g_courses[4].dimension = 0; /* 编程基础 */
    g_courses[4].published = 0;
    g_courses[4].publish_time[0] = '\0';

    g_courses[5].id = 6;
    strcpy(g_courses[5].name, "物联网操作系统");
    strcpy(g_courses[5].class_code, "物联263");
    g_courses[5].credit = 2.5;
    g_courses[5].dimension = 4; /* 系统能力 */
    g_courses[5].published = 0;
    g_courses[5].publish_time[0] = '\0';

    g_student_count = 4;
    /* 学号、姓名、班级、账号、密码 —— 与导入表格一致 */
    g_students[0].id = 1;
    strcpy(g_students[0].sid, "326195000x1");
    strcpy(g_students[0].name, "陈皮子");
    strcpy(g_students[0].class_code, "物联263");
    strcpy(g_students[0].account, "326195000x1");
    strcpy(g_students[0].password, "123456");

    g_students[1].id = 2;
    strcpy(g_students[1].sid, "326195000x2");
    strcpy(g_students[1].name, "草皮子");
    strcpy(g_students[1].class_code, "物联263");
    strcpy(g_students[1].account, "326195000x2");
    strcpy(g_students[1].password, "123456");

    g_students[2].id = 3;
    strcpy(g_students[2].sid, "326195000x3");
    strcpy(g_students[2].name, "牛皮子");
    strcpy(g_students[2].class_code, "物联263");
    strcpy(g_students[2].account, "326195000x3");
    strcpy(g_students[2].password, "123456");

    g_students[3].id = 4;
    strcpy(g_students[3].sid, "326195000x4");
    strcpy(g_students[3].name, "鱼皮子");
    strcpy(g_students[3].class_code, "物联263");
    strcpy(g_students[3].account, "326195000x4");
    strcpy(g_students[3].password, "123456");

    /* 预置 6 门课成绩：4 位学生各有强项，且全部处于“已发布”状态 */
    g_score_count = 0;
    for (i = 0; i < 6; i++) {
        int j;
        Course *k = &g_courses[i];
        k->published = 1;
        strcpy(k->publish_time, t);
        for (j = 0; j < 4; j++) {
            Score *g = &g_scores[g_score_count++];
            g->course_id = k->id;
            strcpy(g->sid, g_students[j].sid);
            g->score = all_scores[i][j];
            g->published = 1;
            strcpy(g->updated, t);
            strcpy(g->comment, all_comments[i][j]);
        }
    }

    g_announce_count = 1;
    g_announces[0].id = 1;
    strcpy(g_announces[0].title, "系统已上线");
    strcpy(g_announces[0].content, "欢迎使用成绩管理系统。老师发布成绩后，同学们在这里即可查看。");
    strcpy(g_announces[0].time, t);
}

/* ---------- 读取 ---------- */

/* 按 Tab 切分一行，允许空字段 */
static int split_tabs(char *line, char *fields[], int max)
{
    int n = 0;
    char *p = line;
    while (n < max) {
        fields[n++] = p;
        p = strchr(p, '\t');
        if (!p) break;
        *p++ = '\0';
    }
    return n;
}

static void load_line(char *line)
{
    char *f[16];
    int n;

    if (line[0] == '\0') return;
    n = split_tabs(line, f, 16);

    if (line[0] == 'T' && n >= 4) {
        strcpy(g_teacher.account, f[1]);
        strcpy(g_teacher.password, f[2]);
        strcpy(g_teacher.name, f[3]);
    } else if (line[0] == 'C' && n >= 4 && g_class_count < MAX_CLASSES) {
        ClassInfo *c = &g_classes[g_class_count++];
        c->id = atoi(f[1]);
        strcpy(c->code, f[2]);
        strcpy(c->name, f[3]);
    } else if (line[0] == 'K' && n >= 7 && g_course_count < MAX_COURSES) {
        Course *k = &g_courses[g_course_count++];
        k->id = atoi(f[1]);
        strcpy(k->name, f[2]);
        strcpy(k->class_code, f[3]);
        k->credit = atof(f[4]);
        k->published = atoi(f[5]);
        strcpy(k->publish_time, f[6]);
        /* 老版本数据没有维度，按课程顺序补一个默认值 */
        k->dimension = (n >= 8) ? atoi(f[7]) : (k->id - 1) % 6;
        if (k->dimension < 0 || k->dimension > 5) k->dimension = 0;
    } else if (line[0] == 'S' && n >= 7 && g_student_count < MAX_STUDENTS) {
        Student *s = &g_students[g_student_count++];
        s->id = atoi(f[1]);
        strcpy(s->sid, f[2]);
        strcpy(s->name, f[3]);
        strcpy(s->class_code, f[4]);
        strcpy(s->account, f[5]);
        strcpy(s->password, f[6]);
    } else if (line[0] == 'G' && n >= 6 && g_score_count < MAX_SCORES) {
        Score *g = &g_scores[g_score_count++];
        g->course_id = atoi(f[1]);
        strcpy(g->sid, f[2]);
        g->score = atof(f[3]);
        g->published = atoi(f[4]);
        strcpy(g->updated, f[5]);
        if (n >= 7) strcpy(g->comment, f[6]);
        else g->comment[0] = '\0';
    } else if (line[0] == 'A' && n >= 5 && g_announce_count < MAX_ANNOUNCES) {
        Announce *a = &g_announces[g_announce_count++];
        a->id = atoi(f[1]);
        strcpy(a->title, f[2]);
        strcpy(a->content, f[3]);
        strcpy(a->time, f[4]);
    }
}

void db_init(void)
{
    FILE *fp = fopen(DB_FILE, "rb");
    char line[2048];

    if (!fp) {
        seed_data();
        db_save();
        return;
    }

    while (fgets(line, sizeof(line), fp)) {
        int len = (int)strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';
        load_line(line);
    }
    fclose(fp);

    if (g_student_count == 0 && g_course_count == 0) {
        seed_data();
        db_save();
    }
}

/* ==================== 七、业务接口实现（原 api.c） ==================== */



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

/* ==================== 八、服务器入口（原 main.c） ==================== */




#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #include <windows.h>
  #include <direct.h>
  #define CLOSE_SOCKET closesocket
#else
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <arpa/inet.h>
  #include <unistd.h>
  #define CLOSE_SOCKET close
#endif

/*
 * main.c —— 服务器入口
 * 流程：启动数据库 -> 监听端口 -> 循环接收请求 -> 是接口就交给 api.c，
 *       是网页/图片等静态文件就从 web/ 目录读出来发回去。
 */

/* 内置网页：HTML/CSS/JS 已编译进 exe，不依赖 web 目录 */
static void serve_static(int fd, const char *url_path)
{
    if (strstr(url_path, "..")) { http_respond_text(fd, 403, "Forbidden"); return; }

    if (strcmp(url_path, "/") == 0 || strcmp(url_path, "/index.html") == 0) {
        http_respond(fd, 200, "text/html; charset=utf-8",
                     WEB_INDEX_HTML, (int)sizeof(WEB_INDEX_HTML) - 1, NULL);
        return;
    }
    if (strcmp(url_path, "/style.css") == 0) {
        http_respond(fd, 200, "text/css; charset=utf-8",
                     WEB_STYLE_CSS, (int)sizeof(WEB_STYLE_CSS) - 1, NULL);
        return;
    }
    if (strcmp(url_path, "/app.js") == 0) {
        http_respond(fd, 200, "application/javascript; charset=utf-8",
                     WEB_APP_JS, (int)sizeof(WEB_APP_JS) - 1, NULL);
        return;
    }
    if (strcmp(url_path, "/manifest.webmanifest") == 0) {
        http_respond(fd, 200, "application/manifest+json",
                     WEB_MANIFEST, (int)sizeof(WEB_MANIFEST) - 1, NULL);
        return;
    }
    if (strcmp(url_path, "/icon.svg") == 0 || strcmp(url_path, "/favicon.ico") == 0) {
        http_respond(fd, 200, "image/svg+xml",
                     WEB_ICON_SVG, (int)sizeof(WEB_ICON_SVG) - 1, NULL);
        return;
    }
    http_respond_text(fd, 404, "页面不存在");
}

/* 打印局域网地址，方便手机访问 */
static void print_lan_address(int port)
{
#ifdef _WIN32
    char host[256] = {0};
    struct addrinfo hints, *res = NULL, *p;
    if (gethostname(host, sizeof(host)) != 0) return;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    if (getaddrinfo(host, NULL, &hints, &res) != 0) return;
    for (p = res; p; p = p->ai_next) {
        struct sockaddr_in *addr = (struct sockaddr_in *)p->ai_addr;
        const char *ip = inet_ntoa(addr->sin_addr);
        if (strcmp(ip, "127.0.0.1") != 0)
            printf("  局域网访问（同一 WiFi 的手机）: http://%s:%d\n", ip, port);
    }
    freeaddrinfo(res);
#else
    (void)port;
#endif
}

int main(int argc, char *argv[])
{
    int port = 8080;
    int server_fd;
    struct sockaddr_in addr;
    int opt = 1;

#ifdef _WIN32
    WSADATA wsa;
    SetConsoleOutputCP(65001);
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("Winsock 初始化失败\n");
        return 1;
    }
    /* 让程序无论从哪里双击，都能找到 web/ 和 data/ */
    {
        char exe[512];
        DWORD n = GetModuleFileNameA(NULL, exe, sizeof(exe));
        if (n > 0) {
            char *p = strrchr(exe, '\\');
            if (p) { *p = '\0'; SetCurrentDirectoryA(exe); }
        }
    }
#endif

    if (argc > 1) port = atoi(argv[1]);
    if (port <= 0 || port > 65535) port = 8080;

    db_init();

    server_fd = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        printf("创建 socket 失败\n");
        return 1;
    }
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((unsigned short)port);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        printf("端口 %d 被占用，换一个端口试试：grade_server.exe 8081\n", port);
        CLOSE_SOCKET(server_fd);
        return 1;
    }
    if (listen(server_fd, 16) < 0) {
        printf("监听失败\n");
        return 1;
    }

    printf("========================================\n");
    printf("  学生成绩管理系统 已启动\n");
    printf("========================================\n");
    printf("  本机访问: http://127.0.0.1:%d\n", port);
    print_lan_address(port);
    printf("  老师账号: cao / 123456\n");
    printf("  学生账号: 326195000x1 ~ 326195000x4 / 123456\n");
    printf("  按 Ctrl+C 关闭服务器\n");
    printf("========================================\n");
#ifdef _WIN32
    {
        char cmd[160];
        snprintf(cmd, sizeof(cmd), "start \"\" http://127.0.0.1:%d", port);
        system(cmd); /* 自动打开浏览器 */
    }
#endif

    for (;;) {
        struct sockaddr_in client_addr;
        int client_len = sizeof(client_addr);
        int client_fd;
        HttpRequest req;
#ifdef _WIN32
        DWORD timeout = 10000; /* 10 秒没数据就断开，避免卡死 */
#else
        struct timeval timeout;
        timeout.tv_sec = 10;
        timeout.tv_usec = 0;
#endif

        client_fd = (int)accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd < 0) continue;
        setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout, sizeof(timeout));
        setsockopt(client_fd, SOL_SOCKET, SO_SNDTIMEO, (const char *)&timeout, sizeof(timeout));

        if (http_recv_request(client_fd, &req)) {
            if (!api_handle(client_fd, &req)) {
                if (strcmp(req.method, "GET") == 0)
                    serve_static(client_fd, req.path);
                else
                    http_respond_text(client_fd, 405, "Method Not Allowed");
            }
        }
        CLOSE_SOCKET(client_fd);
    }

#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}

