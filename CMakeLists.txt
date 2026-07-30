cmake_minimum_required(VERSION 3.10)
project(onenet_cpp_test)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static")

# 需要链接 ws2_32 (Windows Sockets)
link_libraries(ws2_32)

# 通用源文件（不含 main 入口的 .cpp 文件）
set(COMMON_SRC
    src/token.cpp
    src/base64.cpp
    src/sha1.cpp
    src/mqtt_client.cpp
    src/http_client.cpp
)

# 可执行文件 1: MQTT 设备客户端
# 用法: onenet_device <deviceName> <accessKey> [host] [port]
add_executable(onenet_device
    src/main.cpp
    ${COMMON_SRC}
)

# 可执行文件 2: 动态创建设备工具
# 用法: onenet_create_device <productAccessKey> [deviceName]
add_executable(onenet_create_device
    src/main_create_device.cpp
    ${COMMON_SRC}
)
