#ifndef HTTP_CLIENT_H
#define HTTP_CLIENT_H

#include <string>
#include <map>

// 简单的 HTTP POST 客户端（仅支持 plain HTTP，不带 TLS）
class HttpClient {
public:
    HttpClient();

    // 发送 HTTP POST 请求
    // return: HTTP 响应体
    // response_code: 输出 HTTP 状态码
    std::string post(const std::string& host, int port,
                     const std::string& path,
                     const std::map<std::string, std::string>& headers,
                     const std::string& body,
                     int& response_code);
};

#endif
