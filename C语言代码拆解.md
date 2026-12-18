# 学生成绩管理系统 · C 语言代码拆解

> 面向 C 语言初学者：把整个后端拆成 4 个文件、4 层职责，顺着「一个请求怎么走完全程」来读。
> 读完你应能自己加接口、改数据结构、调样式。

---

## 1. 项目全貌

```
grade-system/
├── src/                 C 后端源码
│   ├── main.c           入口：监听端口、accept、分发静态文件/接口
│   ├── http.h / http.c  协议层：解析 HTTP、发响应、表单字段、URL/JSON 编码
│   ├── db.h   / db.c    数据层：全局数组 + data/db.txt 文本持久化
│   └── api.h  / api.c   业务层：登录会话、增删改查、发布成绩、导出
├── web/                 前端（原生 HTML/CSS/JS，无框架）
│   ├── index.html       登录页 + 主界面骨架
│   ├── style.css        手机优先样式
│   └── app.js           登录、渲染、3 秒轮询同步、六维雷达图
├── data/db.txt          全部数据（Tab 分隔的纯文本）
├── build.bat            编译脚本
├── run.bat              启动脚本
└── grade_server.exe     编译产物
```

一句话分工：

> **main.c 管门，http.c 管话术，db.c 管仓库，api.c 管业务。**

---

## 2. 全景调用图

```
浏览器请求
   │
   ▼
main.c  ── accept 到连接
   │
   ├─ http_recv_request()      解析出 method / path / body / cookie
   │
   ▼
api_handle()  路径以 /api/ 开头？
   ├── 是 → api.c 的业务函数 ──┬── db.c    读写全局数组 + db.txt
   │                          └── http.c  拼 JSON、发响应
   └── 否 → serve_static()     从 web/ 读文件，原样发回
```

---

## 3. 模块一：main.c —— 服务器入口

| 函数 | 行号 | 职责 |
|---|---|---|
| `content_type()` | L33 | 按文件后缀返回 `text/html` / `text/css` / `application/javascript` |
| `serve_static()` | L49 | 读 `web/` 下的文件发回浏览器，挡掉 `..` 越权路径 |
| `print_lan_address()` | L97 | 启动时打印局域网 IP，方便手机同一 WiFi 访问 |
| `main()` | L118 | Winsock 初始化 → `db_init()` → socket/bind/listen → 死循环 accept |

核心只有 20 行（L193-L203）：

```c
for (;;) {
    client_fd = accept(server_fd, ...);          // 来一个连接
    if (http_recv_request(client_fd, &req)) {    // 解析成结构体
        if (!api_handle(client_fd, &req))        // 先问是不是接口
            serve_static(client_fd, req.path);   // 不是就当静态文件
    }
    CLOSE_SOCKET(client_fd);
}
```

要点：

- **单线程**：一次只服务一个请求，教学够用，逻辑最直白。
- 每次响应都 `Connection: close`，不做 keep-alive，所以循环里关连接即可。
- 端口可从命令行参数传入：`grade_server.exe 8080`。

---

## 4. 模块二：http.c —— 只懂 HTTP，不懂成绩

### 4.1 收请求 `http_recv_request()`（L79）

1. 一直 `recv` 到出现 `\r\n\r\n`，标记头部结束（L94）。
2. **先读 `Content-Length` 和 `Cookie` 头部，再解析第一行**（L108-L128）。
   > 这里曾有一个真实 bug：先解析第一行会写入 `\0` 截断缓冲区，导致后面找不到 Content-Length，正文为空，登录一直提示「请输入账号」。顺序不能反。
3. 解析第一行 `POST /api/login HTTP/1.1`，切开 method 和 path（L130-L148）。
4. 按 Content-Length 把正文剩余部分读完，存进 `req->body`（L150-L164）。

### 4.2 发响应 `http_respond()`（L185）

手写状态行 + 头部 + 空行 + 正文：

```c
snprintf(header, sizeof(header),
         "HTTP/1.1 %d %s\r\n"
         "Content-Type: %s\r\n"
         "Content-Length: %d\r\n"
         "Connection: close\r\n"
         "%s\r\n",
         status, status_text(status), ctype, body_len, extra_header);
```

`extra_header` 用来塞 `Set-Cookie`（登录时）。

### 4.3 四个字符串小工具

| 函数 | 行号 | 作用 |
|---|---|---|
| `find_header()` | L58 | 在原始请求里按行找头部字段 |
| `url_decode()` | L219 | `%E4%B8%AD` → 中文，`+` → 空格 |
| `form_get()` | L244 | 从 `a=1&b=2` 里取出某个字段 |
| `json_escape()` | L276 | 把 `"` `\` 换行等转义，保证中文评语能安全放进 JSON |

---

## 5. 模块三：db.c —— 全局数组 + 一个文本文件

### 5.1 五个结构体（见 db.h L20-L70）

```c
Teacher  { account, password, name }
ClassInfo{ id, code, name }
Course   { id, name, class_code, credit, dimension, published, publish_time }
Student  { id, sid, name, class_code, account, password }
Score    { course_id, sid, score, published, updated, comment }
Announce { id, title, content, time }
```

关键字段：

- `Course.dimension`：0 编程 / 1 算法 / 2 硬件 / 3 网络 / 4 系统 / 5 创新 —— 六维雷达图的来源。
- `Course.credit`：学分，前端算加权平均排名用。
- `Score.published`：学生能不能看到这条成绩。

### 5.2 所有数据都是全局数组（L20-L35）

```c
Student g_students[MAX_STUDENTS];
int     g_student_count = 0;
Score   g_scores[MAX_SCORES];
int     g_score_count = 0;
```

没有数据库、没有 SQL、没有 malloc。数组 + 计数就是全部存储，任何模块直接读。

### 5.3 启动加载 `db_init()`（L372）

- 有 `data/db.txt` → 逐行 `fgets` → `load_line()` 按首字母分派。
- 没有文件，或文件里没有任何学生和课程 → `seed_data()` 造初始数据并 `db_save()`。

`load_line()`（L318）按 Tab 切分字段，并对老数据做兼容：

- 课程缺第 8 列时，按 `(id - 1) % 6` 补一个默认维度（L344）。
- 成绩缺第 7 列时，评语置空（L361）。

### 5.4 保存 `db_save()`（L146）

把数组整体写回文本，Tab 分隔，一条一行。数据量小，全量重写最省事。

### 5.5 版本号 `db_bump()`（L45）

```c
void db_bump(void) {
    g_version++;   // 内存里 +1
    db_save();     // 立刻落盘
}
```

任何写操作最后都调用它。前端每 3 秒请求 `/api/version`，版本变了就重新拉数据，这就是"学生端自动同步"的全部秘密。

### 5.6 数据文件格式

| 首字母 | 含义 | 字段（Tab 分隔） |
|---|---|---|
| `T` | 老师 | 账号、密码、姓名 |
| `C` | 班级 | id、代号、名称 |
| `K` | 课程 | id、名称、班级代号、学分、已发布、发布时间、维度 |
| `S` | 学生 | id、学号、姓名、班级、账号、密码 |
| `G` | 成绩 | 课程 id、学号、分数、已发布、更新时间、评语 |
| `A` | 公告 | id、标题、内容、时间 |

示例：

```
T	cao	123456	曹老师
K	1	数据结构	物联263	3.00	1	2026-12-14 19:20	1
S	1	326195000x1	陈皮子	物联263	326195000x1	123456
G	1	326195000x1	99.00	1	2026-12-14 19:20	算法思维突出，思路清晰
```

> 直接改这个文件也能改数据，但**必须重启服务器**才会重新加载。运行中请走接口改，否则内存里的旧数据会在下次保存时覆盖你的修改。

---

## 6. 模块四：api.c —— 所有业务

### 6.1 会话：登录态存在内存里

```c
typedef struct {
    char   token[40];
    char   role[12];      // teacher / student
    char   account[40];
    time_t last;
} Session;
static Session g_sessions[64];
```

- 登录成功 → `session_create()` 生成随机 token（L164）→ 用 `Set-Cookie: sid=...` 发回浏览器（L273）。
- 之后每个请求，http.c 把 Cookie 里的 sid 解到 `req->sid`。
- `require_login()`（L195）查会话，12 小时过期。
- `require_teacher()`（L202）再查角色，学生调写接口直接返回 403。

### 6.2 拼 JSON：一个全局缓冲区

```c
static char g_out[1024 * 1024];
static void j_add(const char *fmt, ...);   // 类似 printf，往 g_out 后面追加
```

`j_str()` 会先做 `json_escape` 再包上引号。最后 `send_json()` 一次性发出。没有第三方库，全是 `snprintf`。

### 6.3 接口路由表（`api_handle`，L1030）

| 接口 | 处理函数 | 说明 |
|---|---|---|
| `POST /api/login` | L245 | 校验老师或学生账号，发 Cookie |
| `POST /api/logout` | L298 | 销毁会话，清 Cookie |
| `GET /api/version` | 直接 `send_ok` | 前端轮询用 |
| `GET /api/bootstrap` | L308 | 一次拉全量数据 |
| `/api/class/save` `/api/class/delete` | L484 / L541 | 班级增删改 |
| `/api/course/save` `/api/course/delete` | L574 / L641 | 课程增删改 |
| `/api/student/save` `/api/student/delete` | L670 / L737 | 学生增删改 |
| `/api/score/batch` | L768 | 整班成绩一次保存 |
| `/api/score/publish` | L857 | 发布 / 撤回 |
| `/api/announce/save` `/api/announce/delete` | L897 / L939 | 公告 |
| `/api/password` | L959 | 修改密码 |
| `GET /api/export` | L995 | 导出 CSV |

### 6.4 bootstrap 的权限差异（L308）

- 老师：返回班级、课程、学生、全部成绩、公告。
- 学生：只返回**自己已发布**的成绩 + 班级统计，不泄露其他同学分数。

### 6.5 批量成绩的字符串协议（L768）

没有 JSON 解析器，就用一行文本传多个成绩：

```
items = 326195000x1|99|算法思维突出;326195000x2|92|基础扎实
```

处理逻辑（L785-L850）：

1. 按 `;` 切成一条条。
2. 每条按 `|` 切成：学号、成绩、评语。
3. 成绩留空 → 删除该条成绩。
4. 已存在 → 更新；不存在 → 追加。
5. `g->published = k->published`：新成绩自动跟随课程当前的发布状态。

---

## 7. 一次完整请求：老师点「发布成绩」

1. 前端 `POST /api/score/publish`，body：`course_id=1&action=publish`。
2. main.c 收连接 → `http_recv_request()` 解析 → `api_handle()` 命中路由。
3. `api_score_publish()`（L857）：
   - `require_teacher()` 验身份；
   - 找课程，找不到返回"课程不存在"；
   - 该课一条成绩都没有 → 拒绝"先录入再发布"（L881）；
   - 课程和该课所有成绩 `published = 1`，记录发布时间（L885-L888）。
4. `db_bump()`：版本 +1，写回 db.txt。
5. 返回 `{"ok":true,"version":N}`。
6. 学生端 3 秒后轮询 `/api/version` 发现变化 → 重新 bootstrap → 看到成绩。

---

## 8. 前端里对应的关键位置

| 功能 | 位置 |
|---|---|
| 六维名称 | `web/app.js` L277 `DIMENSIONS` |
| 六维雷达图（纯 SVG） | `renderStudentRadar()`，按维度聚合已发布成绩 |
| 排名：学分加权平均 | `studentAverages()` L320，`sum += 分数 × credit` |
| 成绩录入页 | `renderTeacherScores()` L456 |
| 顶部「发布成绩」按钮 | L495 渲染，L572 绑定 |
| 3 秒轮询 | `checkVersion()` |

> 「鱼皮子第二」不是后端写死的：后端只存分数，排名由前端按学分加权实时算。

---

## 9. 想改功能，改哪里？

| 想做的事 | 去哪改 |
|---|---|
| 改端口 | 启动参数：`grade_server.exe 9000` |
| 加一门课 / 一个班 / 一个学生 | 老师端界面操作，或改 `data/db.txt` 后重启 |
| 加新接口 | `api.c` 写 `static void api_xxx()`，在 `api_handle` 里加一行路由 |
| 改六维名称 | `web/app.js` 的 `DIMENSIONS`，并同步 `db.c` 注释 |
| 改页面样式 | `web/style.css`（手机优先，768px 断点） |
| 改初始数据 | `db.c` 的 `seed_data()`，删掉 `data/db.txt` 后重启 |

### 加一个最简单的接口（练手）

在 `api.c` 里：

```c
static void api_hello(int fd, HttpRequest *req)
{
    j_reset();
    j_add("{\"ok\":true,\"msg\":\"你好，C 语言\"}");
    send_json(fd, 200);
}
```

在 `api_handle` 里加：

```c
if (strcmp(req->path, "/api/hello") == 0) { api_hello(fd, req); return 1; }
```

浏览器访问 `/api/hello` 能看到 JSON 就说明你打通了整条链路。

---

## 10. 编译与运行

### Windows（MSVC）

```bat
build.bat
run.bat
```

### 没有 MSVC / gcc 时（用 Zig 当 C 编译器）

```powershell
zig cc -O2 -Wall -Wextra -o grade_server.exe src\main.c src\http.c src\db.c src\api.c -lws2_32
.\grade_server.exe 8080
```

### 公网访问

本机 8080 起服务后，用隧道映射到公网（Cloudflare / localtunnel 均可）：

```powershell
cloudflared tunnel --url http://localhost:8080
```

---

## 11. 两天学习路线

| 时间 | 目标 | 看什么 |
|---|---|---|
| 第 1 天上午 | 数据怎么存取 | `db.h` 五个结构体 → `db.c` 的 `load_line` / `db_save` |
| 第 1 天下午 | 一个 HTTP 请求长什么样 | `http.c` 的 `http_recv_request` / `http_respond` |
| 第 2 天上午 | 服务器为什么不会退出 | `main.c` 的 accept 循环 |
| 第 2 天下午 | 业务怎么接上去 | `api.c` 的 `api_login` → `api_bootstrap` → `api_score_batch` |
| 加练 | 自己加接口 | 上面的 `/api/hello` |

---

## 12. 常见坑

| 现象 | 原因 | 解决 |
|---|---|---|
| 登录提示「请输入账号」 | 头部解析顺序错了，正文为空 | 先读 Content-Length/Cookie，再解析第一行 |
| 改了 db.txt 没生效 | 服务器内存里是旧数据 | 重启服务器；运行中请走接口改 |
| 学生看不到成绩 | 课程或成绩 `published = 0` | 老师端点「发布成绩」 |
| 手机连不上 | 不在同一网络 / 防火墙 | 用启动时打印的局域网 IP；或走公网隧道 |
| exe 无法运行 | Windows 智能应用控制拦截未签名程序 | 关闭「智能应用控制」后重启 |
