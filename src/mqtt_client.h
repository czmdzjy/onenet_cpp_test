#ifndef MQTT_CLIENT_H
#define MQTT_CLIENT_H

#include <string>
#include <functional>
#include <winsock2.h>

// 收到平台下发的 PUBLISH 消息时的回调
// 参数: topic, payload, payload_len
using OnPublishCallback = std::function<void(const std::string&, const char*, int)>;

class MQTTClient {
public:
    MQTTClient();
    ~MQTTClient();

    // 连接到 OneNET MQTT 服务器
    // host: mqtt.heclouds.com 或 mqtts.heclouds.com
    // port: 1883
    // clientId, username, password, keepalive (秒)
    bool connect(const std::string& host, int port,
                 const std::string& clientId,
                 const std::string& username,
                 const std::string& password,
                 int keepalive = 60);

    // 订阅主题 (QoS 0)
    bool subscribe(const std::string& topic);

    // 发布消息 (QoS 0)
    bool publish(const std::string& topic, const std::string& payload);

    // 持续运行: 处理 PING 和接收消息
    // timeout_ms: select 超时，-1 阻塞，0 立即返回
    // 返回 false 时表示连接断开
    bool loop(int timeout_ms = 1000);

    // 断开连接
    void disconnect();

    bool isConnected() const { return m_connected; }

    // 设置收到消息的回调
    void setOnPublish(OnPublishCallback cb) { m_onPublish = std::move(cb); }

private:
    SOCKET m_sock;
    bool m_connected;
    int m_keepalive;
    time_t m_lastPing;

    OnPublishCallback m_onPublish;

    // 剩余长度编解码
    static int encodeRemainingLen(uint8_t* buf, int len);
    static int decodeRemainingLen(const uint8_t* buf, int& bytes);

    // 发送原始数据
    bool sendAll(const uint8_t* data, int len);
    // 接收指定字节
    bool recvAll(uint8_t* buf, int len);

    // 处理收到的 MQTT 包
    void handleIncoming(uint8_t header, const uint8_t* data, int len);
};

#endif
