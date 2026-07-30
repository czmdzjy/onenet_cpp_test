#ifndef SHA1_H
#define SHA1_H

#include <cstdint>
#include <string>
#include <vector>

class SHA1 {
public:
    SHA1();
    void update(const uint8_t* data, size_t len);
    void update(const std::string& data);
    std::vector<uint8_t> digest();     // 原始 20 字节
    std::string hexDigest();           // 十六进制字符串

private:
    uint64_t m_count;   // 总比特数
    uint32_t m_state[5];
    uint8_t m_buffer[64];
    void processBlock(const uint8_t block[64]);
};

// HMAC-SHA1: 给定 key 和 message，输出 20 字节
std::vector<uint8_t> hmac_sha1(const std::vector<uint8_t>& key, const std::string& message);

#endif
