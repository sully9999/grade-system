#ifndef API_H
#define API_H

#include "http.h"

/* 处理 /api/... 请求；返回 1 表示已处理，0 表示不是接口路径 */
int api_handle(int fd, HttpRequest *req);

#endif
