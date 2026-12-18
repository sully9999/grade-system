#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "api.h"
#include "db.h"
#include "http.h"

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

static const char *content_type(const char *path)
{
    const char *ext = strrchr(path, '.');
    if (!ext) return "application/octet-stream";
    if (strcmp(ext, ".html") == 0) return "text/html; charset=utf-8";
    if (strcmp(ext, ".css") == 0)  return "text/css; charset=utf-8";
    if (strcmp(ext, ".js") == 0)   return "application/javascript; charset=utf-8";
    if (strcmp(ext, ".json") == 0) return "application/json; charset=utf-8";
    if (strcmp(ext, ".svg") == 0)  return "image/svg+xml";
    if (strcmp(ext, ".png") == 0)  return "image/png";
    if (strcmp(ext, ".ico") == 0)  return "image/x-icon";
    if (strcmp(ext, ".webmanifest") == 0) return "application/manifest+json";
    return "application/octet-stream";
}

/* 把 web/ 目录下的文件发给浏览器 */
static void serve_static(int fd, const char *url_path)
{
    char file_path[512];
    FILE *fp;
    long size;
    char *data;

    if (strstr(url_path, "..")) { /* 防止访问上级目录 */
        http_respond_text(fd, 403, "Forbidden");
        return;
    }
    if (strcmp(url_path, "/") == 0) url_path = "/index.html";

    snprintf(file_path, sizeof(file_path), "web%s", url_path);
    fp = fopen(file_path, "rb");
    if (!fp) {
        http_respond_text(fd, 404, "页面不存在");
        return;
    }

    fseek(fp, 0, SEEK_END);
    size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (size < 0 || size > 8 * 1024 * 1024) {
        fclose(fp);
        http_respond_text(fd, 500, "文件太大");
        return;
    }

    data = (char *)malloc(size > 0 ? size : 1);
    if (!data) {
        fclose(fp);
        http_respond_text(fd, 500, "内存不足");
        return;
    }
    if (size > 0 && fread(data, 1, (size_t)size, fp) != (size_t)size) {
        free(data);
        fclose(fp);
        http_respond_text(fd, 500, "读取文件失败");
        return;
    }
    fclose(fp);

    http_respond(fd, 200, content_type(file_path), data, (int)size, NULL);
    free(data);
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
