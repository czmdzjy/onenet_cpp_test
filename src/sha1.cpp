#include "sha1.h"
#include <cstring>

SHA1::SHA1() : m_count(0) {
    m_state[0] = 0x67452301;
    m_state[1] = 0xEFCDAB89;
    m_state[2] = 0x98BADCFE;
    m_state[3] = 0x10325476;
    m_state[4] = 0xC3D2E1F0;
}

static inline uint32_t rotl(uint32_t x, int n) {
    return (x << n) | (x >> (32 - n));
}

static inline uint32_t ch(uint32_t x, uint32_t y, uint32_t z) {
    return (x & y) ^ (~x & z);
}
static inline uint32_t parity(uint32_t x, uint32_t y, uint32_t z) {
    return x ^ y ^ z;
}
static inline uint32_t maj(uint32_t x, uint32_t y, uint32_t z) {
    return (x & y) ^ (x & z) ^ (y & z);
}

void SHA1::processBlock(const uint8_t block[64]) {
    uint32_t w[80];
    for (int i = 0; i < 16; ++i) {
        w[i] = ((uint32_t)block[i*4] << 24)
             | ((uint32_t)block[i*4+1] << 16)
             | ((uint32_t)block[i*4+2] << 8)
             | ((uint32_t)block[i*4+3]);
    }
    for (int i = 16; i < 80; ++i) {
        w[i] = rotl(w[i-3] ^ w[i-8] ^ w[i-14] ^ w[i-16], 1);
    }

    uint32_t a = m_state[0];
    uint32_t b = m_state[1];
    uint32_t c = m_state[2];
    uint32_t d = m_state[3];
    uint32_t e = m_state[4];

    for (int i = 0; i < 80; ++i) {
        uint32_t f, k;
        if (i < 20)       { f = ch(b, c, d);      k = 0x5A827999; }
        else if (i < 40)  { f = parity(b, c, d);   k = 0x6ED9EBA1; }
        else if (i < 60)  { f = maj(b, c, d);      k = 0x8F1BBCDC; }
        else              { f = parity(b, c, d);   k = 0xCA62C1D6; }

        uint32_t temp = rotl(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = rotl(b, 30);
        b = a;
        a = temp;
    }

    m_state[0] += a;
    m_state[1] += b;
    m_state[2] += c;
    m_state[3] += d;
    m_state[4] += e;
}

void SHA1::update(const uint8_t* data, size_t len) {
    size_t idx = (size_t)(m_count >> 3) & 0x3F;
    m_count += (uint64_t)len << 3;
    size_t free = 64 - idx;
    if (len >= free) {
        memcpy(m_buffer + idx, data, free);
        processBlock(m_buffer);
        data += free;
        len -= free;
        while (len >= 64) {
            processBlock(data);
            data += 64;
            len -= 64;
        }
        idx = 0;
    }
    memcpy(m_buffer + idx, data, len);
}

void SHA1::update(const std::string& data) {
    update((const uint8_t*)data.data(), data.size());
}

std::vector<uint8_t> SHA1::digest() {
    uint64_t bits = m_count;
    size_t idx = (size_t)(bits >> 3) & 0x3F;
    uint8_t pad[1] = {0x80};
    update(pad, 1);
    uint8_t zero = 0;
    while (((size_t)(m_count >> 3) & 0x3F) != 56)
        update(&zero, 1);

    uint8_t bits_be[8];
    for (int i = 0; i < 8; ++i)
        bits_be[i] = (uint8_t)(bits >> (56 - i*8));
    update(bits_be, 8);

    std::vector<uint8_t> result(20);
    for (int i = 0; i < 5; ++i) {
        result[i*4]   = (uint8_t)(m_state[i] >> 24);
        result[i*4+1] = (uint8_t)(m_state[i] >> 16);
        result[i*4+2] = (uint8_t)(m_state[i] >> 8);
        result[i*4+3] = (uint8_t)(m_state[i]);
    }
    return result;
}

std::string SHA1::hexDigest() {
    auto d = digest();
    const char hex[] = "0123456789abcdef";
    std::string out;
    for (auto b : d) {
        out += hex[b >> 4];
        out += hex[b & 0x0F];
    }
    return out;
}

// HMAC-SHA1
std::vector<uint8_t> hmac_sha1(const std::vector<uint8_t>& key, const std::string& message) {
    const size_t BLOCK_SIZE = 64;
    std::vector<uint8_t> k(key);
    if (k.size() > BLOCK_SIZE) {
        SHA1 s;
        s.update(k.data(), k.size());
        k = s.digest();
    }
    if (k.size() < BLOCK_SIZE)
        k.resize(BLOCK_SIZE, 0);

    std::vector<uint8_t> ipad(BLOCK_SIZE), opad(BLOCK_SIZE);
    for (size_t i = 0; i < BLOCK_SIZE; ++i) {
        ipad[i] = k[i] ^ 0x36;
        opad[i] = k[i] ^ 0x5C;
    }

    SHA1 inner;
    inner.update(ipad.data(), BLOCK_SIZE);
    inner.update(message);
    auto inner_hash = inner.digest();

    SHA1 outer;
    outer.update(opad.data(), BLOCK_SIZE);
    outer.update(inner_hash.data(), inner_hash.size());
    return outer.digest();
}
