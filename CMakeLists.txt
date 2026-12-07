
cmake_minimum_required(VERSION 3.20)

project(CardGame LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(CardGame src/main.cpp "src/network/Protocol.h" "src/network/JsonCodec.h" "src/network/JsonCodec.cpp" "src/network/FrameCodec.h" "src/network/FrameCodec.cpp" "src/network/TcpSession.cpp" "tests/network/TcpSessionLoopbackTest.cpp" "src/network/HostServer.h" "src/network/HostServer.cpp" "src/network/Client.h" "src/network/Client.cpp")

find_package(nlohmann_json CONFIG REQUIRED)
target_link_libraries(CardGame PRIVATE nlohmann_json::nlohmann_json)

add_executable(JsonCheck tests/network/JsonCheck.cpp "src/network/Protocol.h" "src/network/JsonCodec.h" "src/network/JsonCodec.cpp" "src/network/FrameCodec.h" "src/network/FrameCodec.cpp" "src/network/TcpSession.cpp" "tests/network/TcpSessionLoopbackTest.cpp" "src/network/HostServer.h" "src/network/HostServer.cpp" "src/network/Client.h" "src/network/Client.cpp")

find_package(asio CONFIG REQUIRED)

add_executable(TcpSessionLoopbackTest
    tests/network/TcpSessionLoopbackTest.cpp
    src/network/TcpSession.cpp
    src/network/FrameCodec.cpp
 "src/network/HostServer.h" "src/network/HostServer.cpp" "src/network/Client.h" "src/network/Client.cpp")

target_include_directories(TcpSessionLoopbackTest PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(TcpSessionLoopbackTest PRIVATE asio::asio)

add_executable(AsioCheck tests/network/AsioCheck.cpp "src/network/TcpSession.cpp" "tests/network/TcpSessionLoopbackTest.cpp" "src/network/HostServer.h" "src/network/HostServer.cpp" "src/network/Client.h" "src/network/Client.cpp")
target_link_libraries(AsioCheck PRIVATE asio::asio)

target_link_libraries(JsonCheck PRIVATE nlohmann_json::nlohmann_json)

target_include_directories(CardGame
    PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
