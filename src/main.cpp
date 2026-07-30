#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>

#include "token.h"
#include "mqtt_client.h"

// ======= 配置 =======
static const std::string PRODUCT_ID   = "vLHvF58EEv";
static const std::string DEFAULT_HOST = "mqtt.heclouds.com";
static const int         DEFAULT_PORT = 1883;

// ======= 辅助: 生成消息 ID =======
static std::string msgId() {
    static int seq = 0;
    return std::to_string(++seq);
}

// ======= 主函数 =======
// 用法: onenet_device <deviceName> <accessKey> [host] [port]
int main(int argc, char** argv) {
    if (argc < 3) {
        printf("Usage: %s <deviceName> <accessKey> [host] [port]\n", argv[0]);
        return 1;
    }

    std::string deviceName = argv[1];
    std::string accessKey  = argv[2];
    std::string mqttHost   = (argc >= 4) ? argv[3] : DEFAULT_HOST;
    int         mqttPort   = (argc >= 5) ? std::stoi(argv[4]) : DEFAULT_PORT;

    printf("========================================\n");
    printf("  OneNET Device: %s\n", deviceName.c_str());
    printf("  Server: %s:%d\n", mqttHost.c_str(), mqttPort);
    printf("========================================\n");

    // 1. 生成 token
    printf("\n[1/3] Generating token...\n");
    std::string token = build_onenet_token(PRODUCT_ID, deviceName, accessKey, 86400);
    printf("  Token generated.\n");

    // 2. MQTT 连接
    printf("\n[2/3] Connecting to OneNET...\n");

    MQTTClient client;
    if (!client.connect(mqttHost, mqttPort, deviceName, PRODUCT_ID, token, 60)) {
        fprintf(stderr, "ERROR: MQTT connect failed!\n");
        return 1;
    }
    printf("  Connected OK.\n");

    // 3. 订阅主题
    printf("\n[3/3] Subscribing topics...\n");

    std::string topic_set = "$sys/" + PRODUCT_ID + "/" + deviceName + "/thing/property/set";
    if (!client.subscribe(topic_set)) {
        fprintf(stderr, "  Subscribe property/set FAILED!\n");
    }

    std::string topic_post_reply = "$sys/" + PRODUCT_ID + "/" + deviceName + "/thing/property/post/reply";
    if (!client.subscribe(topic_post_reply)) {
        fprintf(stderr, "  Subscribe property/post/reply FAILED!\n");
    }

    // 记录平台下发的属性值
    double desired_temp   = 25.0;
    bool   desired_switch = false;

    // 设置收到下发的回调
    client.setOnPublish([&](const std::string& topic, const char* payload, int len) {
        if (topic.find("/thing/property/set") != std::string::npos
            && topic.find("set_reply") == std::string::npos) {
            printf("\n<<< Received property/set: %s\n", std::string(payload, len).c_str());

            // 从 JSON 中提取 id 字段
            std::string p(payload, len);
            std::string req_id;
            size_t id_pos = p.find("\"id\"");
            if (id_pos != std::string::npos) {
                size_t colon = p.find(':', id_pos);
                size_t q1 = p.find('"', colon + 1);
                if (q1 != std::string::npos) {
                    size_t q2 = p.find('"', q1 + 1);
                    if (q2 != std::string::npos)
                        req_id = p.substr(q1 + 1, q2 - q1 - 1);
                }
            }
            if (req_id.empty()) req_id = msgId();

            // 从 JSON 中提取 temp 值
            size_t temp_pos = p.find("\"temp\"");
            if (temp_pos != std::string::npos) {
                size_t colon = p.find(':', temp_pos + 6);
                if (colon != std::string::npos) {
                    size_t val_start = p.find_first_of("0123456789", colon);
                    if (val_start != std::string::npos) {
                        size_t val_end = p.find_first_not_of("0123456789.-+eE", val_start);
                        std::string val_str = p.substr(val_start, val_end - val_start);
                        desired_temp = std::stod(val_str);
                        printf("  -> Stored temp=%.1f for next report\n", desired_temp);
                    }
                }
            }

            // 从 JSON 中提取 switch 值
            size_t sw_pos = p.find("\"switch\"");
            if (sw_pos != std::string::npos) {
                size_t colon = p.find(':', sw_pos + 8);
                if (colon != std::string::npos) {
                    size_t tpos = p.find("true", colon);
                    size_t fpos = p.find("false", colon);
                    if (tpos != std::string::npos && tpos < colon + 8)
                        desired_switch = true;
                    else if (fpos != std::string::npos && fpos < colon + 8)
                        desired_switch = false;
                    printf("  -> Stored switch=%s for next report\n", desired_switch ? "true" : "false");
                }
            }

            std::string reply_topic = "$sys/" + PRODUCT_ID + "/" + deviceName + "/thing/property/set_reply";
            std::string reply = "{\"id\":\"" + req_id + "\",\"code\":200,\"msg\":\"success\"}";
            client.publish(reply_topic, reply);
            printf(">>> Replied: success\n");
        }
    });

    // 主循环
    printf("\n--- Device running (publish temp & switch every 10s) ---\n\n");

    std::string pub_topic = "$sys/" + PRODUCT_ID + "/" + deviceName + "/thing/property/post";

    int counter = 0;
    time_t last_report = 0;

    while (client.isConnected()) {
        auto now = std::time(nullptr);
        if (now - last_report >= 10) {
            last_report = now;
            int64_t ts = (int64_t)now * 1000;

            char json_buf[384];
            snprintf(json_buf, sizeof(json_buf),
                R"({"id":"%s","version":"1.0","params":{"temp":{"value":%.1f,"time":%lld},"switch":{"value":%s,"time":%lld}}})",
                msgId().c_str(), desired_temp, (long long)ts,
                desired_switch ? "true" : "false", (long long)ts);
            std::string payload(json_buf);

            printf("[%d] temp=%.1f C  switch=%s ... ",
                ++counter, desired_temp, desired_switch ? "ON" : "OFF");
            if (client.publish(pub_topic, payload))
                printf("OK\n");
            else
                printf("FAILED\n");
        }

        if (!client.loop(1000)) {
            fprintf(stderr, "ERROR: Disconnected!\n");
            break;
        }
    }

    printf("\nDisconnected.\n");
    return 0;
}
