#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "http.h"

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
