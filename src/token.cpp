#include "token.h"
#include "sha1.h"
#include "base64.h"

#include <ctime>
#include <cctype>

// URL 编码 (简易实现，避免使用 ostringstream)
static std::string url_encode(const std::string& s) {
    const char hex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 2);
    for (unsigned char ch : s) {
        if (isalnum(ch) || ch == '-' || ch == '_' || ch == '.' || ch == '~')
            out += ch;
        else {
            out += '%';
            out += hex[ch >> 4];
            out += hex[ch & 0x0F];
        }
    }
    return out;
}

std::string build_onenet_token(
    const std::string& productId,
    const std::string& deviceName,
    const std::string& accessKey,
    int ttl)
{
    std::string version = "2018-10-31";
    std::string res = "products/" + productId + "/devices/" + deviceName;

    // 过期时间
    auto now = std::time(nullptr);
    long et_long = (long)now + ttl;
    std::string et = std::to_string(et_long);

    std::string method = "sha1";

    // 签名原文
    std::string org = et + "\n" + method + "\n" + res + "\n" + version;

    // 对 accessKey 做 base64 解码
    auto key_bytes = base64_decode(accessKey);

    // HMAC-SHA1
    auto sign_bytes = hmac_sha1(key_bytes, org);

    // 对签名结果做 base64 编码
    std::string sign_b64 = base64_encode(sign_bytes);

    // URL 编码
    std::string sign = url_encode(sign_b64);
    std::string res_enc = url_encode(res);

    // 拼接 token
    return "version=" + version
         + "&res=" + res_enc
         + "&et=" + et
         + "&method=" + method
         + "&sign=" + sign;
}

std::string build_onenet_product_token(
    const std::string& productId,
    const std::string& productAccessKey,
    int ttl)
{
    std::string version = "2018-10-31";
    std::string res = "products/" + productId;

    auto now = std::time(nullptr);
    long et_long = (long)now + ttl;
    std::string et = std::to_string(et_long);

    std::string method = "sha1";

    std::string org = et + "\n" + method + "\n" + res + "\n" + version;

    auto key_bytes = base64_decode(productAccessKey);
    auto sign_bytes = hmac_sha1(key_bytes, org);

    std::string sign_b64 = base64_encode(sign_bytes);
    std::string sign = url_encode(sign_b64);
    std::string res_enc = url_encode(res);

    return "version=" + version
         + "&res=" + res_enc
         + "&et=" + et
         + "&method=" + method
         + "&sign=" + sign;
}
