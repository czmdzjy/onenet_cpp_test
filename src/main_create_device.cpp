#include <cstdio>
#include <cstdlib>
#include <string>
#include <map>
#include "http_client.h"
#include "token.h"

// OneNET HTTP API 配置
static const std::string PRODUCT_ID   = "vLHvF58EEv";
static const std::string API_HOST     = "api.heclouds.com";
static const int         API_PORT     = 80;

// 用法: onenet_create_device <productAccessKey> [deviceName]
int main(int argc, char** argv) {
    if (argc < 2) {
        printf("Usage: %s <productAccessKey> [deviceName]\n", argv[0]);
        printf("\n");
        printf("  productAccessKey : 产品密钥（在 OneNET 控制台 > 产品开发 > cpp_test_product > 产品信息 中获取）\n");
        printf("  deviceName       : 要创建的设备名称（可选，默认 device_c）\n");
        return 1;
    }

    std::string productAccessKey = argv[1];
    std::string deviceName = (argc >= 3) ? argv[2] : "device_c";

    printf("========================================\n");
    printf("  OneNET Device Creator\n");
    printf("  ProductID : %s\n", PRODUCT_ID.c_str());
    printf("  New device: %s\n", deviceName.c_str());
    printf("  API       : %s:%d\n", API_HOST, API_PORT);
    printf("========================================\n\n");

    HttpClient http;

    // 1. 生成产品级 token
    printf("[1/3] Generating product-level token...\n");
    std::string token = build_onenet_product_token(PRODUCT_ID, productAccessKey, 600);
    printf("  Token generated OK (valid 10 min).\n\n");

    // 2. 调用 API 创建设备
    printf("[2/3] Creating device \"%s\" via OneNET API...\n", deviceName.c_str());

    std::string body = "{"
        "\"product_id\":\"" + PRODUCT_ID + "\","
        "\"device_name\":\"" + deviceName + "\","
        "\"desc\":\"Created by C++ HTTP API\""
        "}";

    std::map<std::string, std::string> headers;
    headers["Content-Type"] = "application/json";
    headers["Authorization"] = token;

    int code = 0;
    std::string resp = http.post(API_HOST, API_PORT,
        "/common?action=COMCreateDevice&version=1",
        headers, body, code);

    printf("  HTTP status: %d\n", code);
    printf("  Response: %s\n\n", resp.c_str());

    // 3. 解析结果
    printf("[3/3] Result:\n");
    if (code == 200) {
        printf("  SUCCESS! Device \"%s\" created on OneNET.\n", deviceName.c_str());
        printf("  You can now check it in:\n");
        printf("    OneNET Console > 设备管理 > %s\n", deviceName.c_str());
    } else if (code == 401) {
        printf("  Authorization failed (HTTP 401).\n");
        printf("  Possible causes:\n");
        printf("    - The productAccessKey is incorrect\n");
        printf("    - The token is malformed or expired\n");
    } else {
        printf("  Device creation returned status %d.\n", code);
    }

    printf("\nDone.\n");
    return 0;
}
