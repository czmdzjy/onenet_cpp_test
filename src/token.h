#ifndef TOKEN_H
#define TOKEN_H

#include <string>

// 生成 OneNET MQTT 连接用的 token（设备级）
// res = products/{productId}/devices/{deviceName}
// 使用设备密钥签名
std::string build_onenet_token(
    const std::string& productId,
    const std::string& deviceName,
    const std::string& accessKey,
    int ttl = 86400);

// 生成 OneNET HTTP API 用的 token（产品级）
// res = products/{productId}
// 使用产品密钥签名（用于创建设备等产品级操作）
std::string build_onenet_product_token(
    const std::string& productId,
    const std::string& productAccessKey,
    int ttl = 86400);

#endif
