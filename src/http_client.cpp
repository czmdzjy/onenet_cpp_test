#include "http_client.h"
#include <cstdio>
#include <cstring>
#include <sstream>
#include <winsock2.h>

#pragma comment(lib, "ws2_32.lib")

HttpClient::HttpClient() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
}

std::string HttpClient::post(const std::string& host, int port,
                              const std::string& path,
                              const std::map<std::string, std::string>& headers,
                              const std::string& body,
                              int& response_code)
{
    response_code = 0;

    // DNS 解析
    hostent* he = gethostbyname(host.c_str());
    if (!he) return "ERROR: DNS resolution failed";

    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID_SOCKET) return "ERROR: socket() failed";

    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons((u_short)port);
    memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);

    // TCP 连接
    if (::connect(s, (sockaddr*)&addr, sizeof(addr)) < 0) {
        closesocket(s);
        return "ERROR: TCP connect failed";
    }

    // 构建 HTTP 请求
    std::ostringstream req;
    req << "POST " << path << " HTTP/1.1\r\n";
    req << "Host: " << host << "\r\n";
    for (auto& h : headers) {
        req << h.first << ": " << h.second << "\r\n";
    }
    req << "Content-Length: " << body.size() << "\r\n";
    req << "Connection: close\r\n";
    req << "\r\n";
    req << body;

    std::string request = req.str();

    // 发送请求
    int sent = 0;
    while (sent < (int)request.size()) {
        int ret = ::send(s, request.c_str() + sent, (int)request.size() - sent, 0);
        if (ret <= 0) { closesocket(s); return "ERROR: send failed"; }
        sent += ret;
    }

    // 接收响应
    std::string response;
    char buf[4096];
    int received;
    while ((received = ::recv(s, buf, sizeof(buf) - 1, 0)) > 0) {
        buf[received] = '\0';
        response += buf;
    }
    closesocket(s);

    // 解析状态码
    // 格式: "HTTP/1.1 200 OK\r\n..."
    if (response.substr(0, 9) == "HTTP/1.1 ") {
        response_code = std::stoi(response.substr(9, 3));
    }

    // 提取 body（在 \r\n\r\n 之后）
    size_t pos = response.find("\r\n\r\n");
    if (pos != std::string::npos) {
        return response.substr(pos + 4);
    }

    return response;
}
