cmake_minimum_required(VERSION 3.20)

# Keep debug symbols in object files with modern CMake/MSVC.
if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>" CACHE STRING
        "MSVC debug information format")
endif()

project(CardGame LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(nlohmann_json CONFIG REQUIRED)
find_package(asio CONFIG REQUIRED)

add_library(CardGameNetwork
    src/network/Client.cpp
    src/network/FrameCodec.cpp
    src/network/HostCommandDispatcher.cpp
    src/network/HostServer.cpp
    src/network/JsonCodec.cpp
    src/network/NetworkBattleGateway.cpp
    src/network/NetworkClient.cpp
    src/network/NetworkHost.cpp
    src/network/RoomSession.cpp
    src/network/TcpSession.cpp
)
target_include_directories(CardGameNetwork PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(CardGameNetwork PUBLIC asio::asio nlohmann_json::nlohmann_json)

if(WIN32)
    target_compile_definitions(CardGameNetwork PUBLIC _WIN32_WINNT=0x0A00)
endif()

add_library(GameCore
    src/core/BattleEngine.cpp
    src/core/GameplayData.cpp
    src/core/AdventureController.cpp
    src/core/HostBattleSession.cpp
    src/core/replay/AdventureReplay.cpp
)
target_include_directories(GameCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(GameCore PRIVATE nlohmann_json::nlohmann_json)

configure_file(data/cardgame.json data/cardgame.json COPYONLY)

add_executable(CardGame src/main.cpp)
target_link_libraries(CardGame PRIVATE CardGameNetwork)

add_executable(CardGameCoreDemo src/core_demo.cpp)
target_link_libraries(CardGameCoreDemo PRIVATE GameCore)

include(CTest)
if(BUILD_TESTING)
    add_executable(CardGameCombatTests tests/CombatTests.cpp)
    target_link_libraries(CardGameCombatTests PRIVATE GameCore)

    add_test(NAME CombatBoundaries COMMAND CardGameCombatTests)
    add_test(NAME CoreDemo COMMAND CardGameCoreDemo)
    add_test(NAME AdventureReplayRoundTrip COMMAND CardGameCoreDemo --record
        "${CMAKE_CURRENT_BINARY_DIR}/AdventureRoundTrip.replay")

    add_executable(JsonCheck tests/network/JsonCheck.cpp)
    target_link_libraries(JsonCheck PRIVATE CardGameNetwork)

    add_executable(AsioCheck tests/network/AsioCheck.cpp)
    target_link_libraries(AsioCheck PRIVATE CardGameNetwork)

    add_executable(TcpSessionLoopbackTest tests/network/TcpSessionLoopbackTest.cpp)
    target_link_libraries(TcpSessionLoopbackTest PRIVATE CardGameNetwork)

    add_executable(NetworkFlowTest tests/network/NetworkFlowTest.cpp)
    target_link_libraries(NetworkFlowTest PRIVATE CardGameNetwork)

    add_test(NAME NetworkFlowTest COMMAND NetworkFlowTest)
    add_test(NAME JsonCheck COMMAND JsonCheck)
    add_test(NAME AsioCheck COMMAND AsioCheck)
    add_test(NAME TcpSessionLoopbackTest COMMAND TcpSessionLoopbackTest)

    set_tests_properties(
        JsonCheck AsioCheck TcpSessionLoopbackTest NetworkFlowTest
        PROPERTIES TIMEOUT 30
    )
endif()

