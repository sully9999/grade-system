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
