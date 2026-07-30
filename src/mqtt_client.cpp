#include "mqtt_client.h"
#include <cstdio>
#include <cstring>
#include <ctime>
#include <vector>

MQTTClient::MQTTClient() : m_sock(INVALID_SOCKET), m_connected(false), m_keepalive(60), m_lastPing(0) {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
}

MQTTClient::~MQTTClient() {
    disconnect();
    WSACleanup();
}

// ---- 剩余长度编码 ----
int MQTTClient::encodeRemainingLen(uint8_t* buf, int len) {
    int count = 0;
    do {
        uint8_t byte = len % 128;
        len /= 128;
        if (len > 0) byte |= 0x80;
        buf[count++] = byte;
    } while (len > 0);
    return count;
}

int MQTTClient::decodeRemainingLen(const uint8_t* buf, int& bytes) {
    int multiplier = 1;
    int value = 0;
    bytes = 0;
    do {
        value += (buf[bytes] & 0x7F) * multiplier;
        multiplier *= 128;
    } while ((buf[bytes++] & 0x80) != 0);
    return value;
}

bool MQTTClient::sendAll(const uint8_t* data, int len) {
    int sent = 0;
    while (sent < len) {
        int ret = ::send(m_sock, (const char*)(data + sent), len - sent, 0);
        if (ret <= 0) return false;
        sent += ret;
    }
    return true;
}

bool MQTTClient::recvAll(uint8_t* buf, int len) {
    int received = 0;
    while (received < len) {
        int ret = ::recv(m_sock, (char*)(buf + received), len - received, 0);
        if (ret <= 0) return false;
        received += ret;
    }
    return true;
}

bool MQTTClient::connect(const std::string& host, int port,
                          const std::string& clientId,
                          const std::string& username,
                          const std::string& password,
                          int keepalive)
{
    m_keepalive = keepalive;

    // 解析主机名
    struct hostent* he = gethostbyname(host.c_str());
    if (!he) return false;

    m_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (m_sock == INVALID_SOCKET) return false;

    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons((u_short)port);
    memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);

    if (::connect(m_sock, (sockaddr*)&addr, sizeof(addr)) < 0) {
        closesocket(m_sock);
        m_sock = INVALID_SOCKET;
        return false;
    }

    // ---- 构建 MQTT CONNECT 报文 ----
    std::vector<uint8_t> payload;
    // Client ID (length-prefixed)
    int cid_len = (int)clientId.size();
    payload.push_back((cid_len >> 8) & 0xFF);
    payload.push_back(cid_len & 0xFF);
    payload.insert(payload.end(), clientId.begin(), clientId.end());

    // Username
    int uname_len = (int)username.size();
    payload.push_back((uname_len >> 8) & 0xFF);
    payload.push_back(uname_len & 0xFF);
    payload.insert(payload.end(), username.begin(), username.end());

    // Password
    int pwd_len = (int)password.size();
    payload.push_back((pwd_len >> 8) & 0xFF);
    payload.push_back(pwd_len & 0xFF);
    payload.insert(payload.end(), password.begin(), password.end());

    // Variable header
    uint8_t var_header[] = {
        0x00, 0x04, 'M', 'Q', 'T', 'T',  // 协议名
        0x04,                              // 协议级别 MQTT 3.1.1
        0xC2,                              // 连接标志: CleanSession + Username + Password
        (uint8_t)(keepalive >> 8),         // Keepalive 高字节
        (uint8_t)(keepalive & 0xFF)        // Keepalive 低字节
    };

    // Fixed header
    int remaining = (int)sizeof(var_header) + (int)payload.size();
    uint8_t fixed_header[5];
    fixed_header[0] = 0x10;  // CONNECT
    int flen = encodeRemainingLen(fixed_header + 1, remaining);

    std::vector<uint8_t> packet;
    packet.insert(packet.end(), fixed_header, fixed_header + 1 + flen);
    packet.insert(packet.end(), var_header, var_header + sizeof(var_header));
    packet.insert(packet.end(), payload.begin(), payload.end());

    if (!sendAll(packet.data(), (int)packet.size())) {
        disconnect();
        return false;
    }

    // 读取 CONNACK
    uint8_t connack[4];
    if (!recvAll(connack, 4)) {
        disconnect();
        return false;
    }

    if (connack[0] != 0x20 || connack[3] != 0) {
        disconnect();
        return false;
    }

    m_connected = true;
    m_lastPing = std::time(nullptr);
    return true;
}

bool MQTTClient::subscribe(const std::string& topic) {
    if (!m_connected) return false;

    // Variable header: packet ID (固定为 1)
    uint8_t var[] = { 0x00, 0x01 };

    // Payload: topic + QoS
    std::vector<uint8_t> payload;
    int tlen = (int)topic.size();
    payload.push_back((tlen >> 8) & 0xFF);
    payload.push_back(tlen & 0xFF);
    payload.insert(payload.end(), topic.begin(), topic.end());
    payload.push_back(0x00);  // QoS 0

    int remaining = (int)sizeof(var) + (int)payload.size();
    uint8_t fixed[5];
    fixed[0] = 0x82;  // SUBSCRIBE
    int flen = encodeRemainingLen(fixed + 1, remaining);

    std::vector<uint8_t> packet;
    packet.insert(packet.end(), fixed, fixed + 1 + flen);
    packet.insert(packet.end(), var, var + sizeof(var));
    packet.insert(packet.end(), payload.begin(), payload.end());

    if (!sendAll(packet.data(), (int)packet.size())) {
        return false;
    }

    // 读取 SUBACK
    uint8_t suback[5];
    if (!recvAll(suback, 5)) {
        return false;
    }
    if (suback[0] != 0x90) {
        return false;
    }

    printf("Subscribed OK: %s\n", topic.c_str());
    return true;
}

bool MQTTClient::publish(const std::string& topic, const std::string& payload) {
    if (!m_connected) return false;

    std::vector<uint8_t> var_payload;
    int tlen = (int)topic.size();
    var_payload.push_back((tlen >> 8) & 0xFF);
    var_payload.push_back(tlen & 0xFF);
    var_payload.insert(var_payload.end(), topic.begin(), topic.end());
    var_payload.insert(var_payload.end(), payload.begin(), payload.end());

    int remaining = (int)var_payload.size();
    uint8_t fixed[5];
    fixed[0] = 0x30;  // PUBLISH QoS 0
    int flen = encodeRemainingLen(fixed + 1, remaining);

    std::vector<uint8_t> packet;
    packet.insert(packet.end(), fixed, fixed + 1 + flen);
    packet.insert(packet.end(), var_payload.begin(), var_payload.end());

    if (!sendAll(packet.data(), (int)packet.size())) {
        return false;
    }
    return true;
}

void MQTTClient::handleIncoming(uint8_t header, const uint8_t* data, int len) {
    uint8_t type = header & 0xF0;
    if (type == 0x30) {  // PUBLISH
        if (len < 2) return;
        int tlen = ((int)data[0] << 8) | data[1];
        if (len < 2 + tlen) return;
        std::string topic((const char*)data + 2, tlen);
        std::string payload((const char*)data + 2 + tlen, len - 2 - tlen);

        printf("<<< Received on [%s]: %s\n", topic.c_str(), payload.c_str());

        if (m_onPublish)
            m_onPublish(topic, payload.data(), (int)payload.size());
    }
}

bool MQTTClient::loop(int timeout_ms) {
    if (!m_connected) return false;

    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(m_sock, &fds);

    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    int ret = select(0, &fds, nullptr, nullptr, &tv);
    if (ret < 0) {
        disconnect();
        return false;
    }

    if (ret > 0 && FD_ISSET(m_sock, &fds)) {
        uint8_t header = 0;
        if (recv(m_sock, (char*)&header, 1, 0) <= 0) {
            disconnect();
            return false;
        }
        uint8_t lenbuf[4];
        int len_bytes = 0;
        for (int i = 0; i < 4; ++i) {
            if (recv(m_sock, (char*)&lenbuf[i], 1, 0) <= 0) {
                disconnect();
                return false;
            }
            len_bytes++;
            if (!(lenbuf[i] & 0x80))
                break;
        }
        int remaining = decodeRemainingLen(lenbuf, len_bytes);
        if (remaining > 0 && remaining < 65536) {
            std::vector<uint8_t> body(remaining);
            if (!recvAll(body.data(), remaining)) {
                disconnect();
                return false;
            }
            handleIncoming(header, body.data(), remaining);
        }
    }

    // PING keep-alive
    auto now = std::time(nullptr);
    if (now - m_lastPing >= m_keepalive * 3 / 4) {
        uint8_t ping[] = { 0xC0, 0x00 };
        if (!sendAll(ping, 2)) {
            disconnect();
            return false;
        }
        m_lastPing = now;
    }

    return true;
}

void MQTTClient::disconnect() {
    if (m_connected && m_sock != INVALID_SOCKET) {
        uint8_t disc[] = { 0xE0, 0x00 };
        sendAll(disc, 2);
    }
    if (m_sock != INVALID_SOCKET) {
        closesocket(m_sock);
        m_sock = INVALID_SOCKET;
    }
    m_connected = false;
    printf("MQTT disconnected.\n");
}
