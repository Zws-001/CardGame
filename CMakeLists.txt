cmake_minimum_required(VERSION 3.20)

if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT
        "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>"
        CACHE STRING "MSVC debug information format")
endif()

set(APP_NAME CardGame)
project(${APP_NAME} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CARDGAME_BUILD_NETWORK "Build the network module and its tests" ON)
option(CARDGAME_BUILD_CORE "Build the pure C++ game core and its tests" ON)
option(CARDGAME_BUILD_FRONTEND "Build the Cocos2d-x game frontend" ON)

if(CARDGAME_BUILD_CORE)
    find_package(nlohmann_json CONFIG REQUIRED)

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
endif()

if(CARDGAME_BUILD_NETWORK)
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
    if(TARGET GameCore)
        target_sources(CardGameNetwork PRIVATE src/network/CoreBattleBackend.cpp)
        target_link_libraries(CardGameNetwork PRIVATE GameCore)
        target_compile_definitions(CardGameNetwork PUBLIC CARDGAME_NETWORK_WITH_CORE)
    endif()
endif()

if(CARDGAME_BUILD_FRONTEND)
if(NOT DEFINED COCOS2DX_ROOT_PATH OR COCOS2DX_ROOT_PATH STREQUAL "")
    if(DEFINED ENV{COCOS2DX_ROOT})
        set(COCOS2DX_ROOT_PATH "$ENV{COCOS2DX_ROOT}")
    else()
        set(COCOS2DX_ROOT_PATH "D:/cocos/cocos2d-x-git")
    endif()
endif()

if(NOT EXISTS "${COCOS2DX_ROOT_PATH}/cocos/CMakeLists.txt")
    message(FATAL_ERROR
        "Cocos2d-x was not found at ${COCOS2DX_ROOT_PATH}. "
        "Pass -DCOCOS2DX_ROOT_PATH=<path-to-cocos2d-x>."
    )
endif()

set(CMAKE_MODULE_PATH "${COCOS2DX_ROOT_PATH}/cmake/Modules/")
include(CocosBuildSet)

# Cocos2d-x v4 predates the newer Windows SDK aliases used by VS 2026.
if(WIN32 AND MSVC)
    add_compile_definitions(NOMINMAX)
endif()

add_subdirectory("${COCOS2DX_ROOT_PATH}/cocos" "${ENGINE_BINARY_PATH}/cocos/core")

if(WIN32 AND MSVC)
    target_compile_options(
        cocos2d
        PRIVATE
            "/FI${CMAKE_CURRENT_SOURCE_DIR}/cmake/windows_sdk_compat.h"
    )
endif()

set(GAME_SOURCE
    Classes/AppDelegate.cpp
    Classes/ui/scenes/MainMenuScene.cpp
    Classes/ui/scenes/BattleScene.cpp
    Classes/ui/scenes/CharacterSelectScene.cpp
    Classes/ui/scenes/AdventureMapScene.cpp
    Classes/ui/scenes/RewardScene.cpp
    Classes/ui/scenes/ResultScene.cpp
    Classes/ui/scenes/MultiplayerScene.cpp
    Classes/ui/scenes/RoomScene.cpp
    Classes/ui/scenes/RestSiteScene.cpp
    Classes/ui/scenes/TreasureScene.cpp
    Classes/ui/scenes/EventScene.cpp
    Classes/ui/SceneNavigator.cpp
    Classes/ui/UiFactory.cpp
    Classes/ui/UiStateMachine.cpp
    Classes/ui/assets/AssetLibrary.cpp
    Classes/ui/demo/AdventureSession.cpp
    Classes/ui/demo/CoopRunSession.cpp
    Classes/ui/demo/DemoData.cpp
    Classes/ui/demo/MultiplayerMapSession.cpp
    Classes/ui/widgets/CardView.cpp
    Classes/ui/widgets/BattleCardView.cpp
    Classes/ui/widgets/CardGridPanel.cpp
    Classes/ui/widgets/BattleHud.cpp
    Classes/ui/widgets/PlayerDisplay.cpp
    Classes/ui/widgets/EnemyDisplay.cpp
    Classes/ui/widgets/HandView.cpp
    Classes/ui/widgets/PlayerPanel.cpp
    Classes/ui/widgets/TeammatePanel.cpp
    Classes/ui/widgets/EnemyPanel.cpp
    Classes/ui/widgets/EnergyOrb.cpp
    Classes/ui/widgets/PileView.cpp
    Classes/ui/widgets/ToastView.cpp
    proj.win32/main.cpp
    proj.win32/game.rc
)

set(GAME_HEADER
    Classes/AppDelegate.h
    Classes/ui/scenes/MainMenuScene.h
    Classes/ui/scenes/BattleScene.h
    Classes/ui/scenes/CharacterSelectScene.h
    Classes/ui/scenes/AdventureMapScene.h
    Classes/ui/scenes/RewardScene.h
    Classes/ui/scenes/ResultScene.h
    Classes/ui/scenes/MultiplayerScene.h
    Classes/ui/scenes/RoomScene.h
    Classes/ui/scenes/RestSiteScene.h
    Classes/ui/scenes/TreasureScene.h
    Classes/ui/scenes/EventScene.h
    Classes/ui/SceneNavigator.h
    Classes/ui/BattleRoomInfo.h
    Classes/ui/UiFactory.h
    Classes/ui/UiTheme.h
    Classes/ui/UiStateMachine.h
    Classes/ui/assets/AssetLibrary.h
    Classes/ui/demo/AdventureSession.h
    Classes/ui/demo/CoopRunSession.h
    Classes/ui/demo/DemoData.h
    Classes/ui/demo/MultiplayerMapSession.h
    Classes/ui/widgets/CardView.h
    Classes/ui/widgets/BattleCardView.h
    Classes/ui/widgets/CardGridPanel.h
    Classes/ui/widgets/BattleHud.h
    Classes/ui/widgets/PlayerDisplay.h
    Classes/ui/widgets/EnemyDisplay.h
    Classes/ui/widgets/HandView.h
    Classes/ui/widgets/PlayerPanel.h
    Classes/ui/widgets/TeammatePanel.h
    Classes/ui/widgets/EnemyPanel.h
    Classes/ui/widgets/EnergyOrb.h
    Classes/ui/widgets/PileView.h
    Classes/ui/widgets/ToastView.h
    proj.win32/main.h
    proj.win32/resource.h
)

set(GAME_RES_FOLDER "${CMAKE_CURRENT_SOURCE_DIR}/Resources")
if(APPLE OR WINDOWS)
    cocos_mark_multi_resources(common_res_files RES_TO "Resources" FOLDERS ${GAME_RES_FOLDER})
endif()

list(APPEND GAME_SOURCE ${common_res_files})

add_executable(${APP_NAME} ${GAME_SOURCE} ${GAME_HEADER})
target_compile_features(${APP_NAME} PRIVATE cxx_std_17)
set_target_properties(${APP_NAME} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_link_libraries(${APP_NAME} PRIVATE cocos2d)
if(TARGET CardGameNetwork)
    target_link_libraries(${APP_NAME} PRIVATE CardGameNetwork)
endif()
target_include_directories(${APP_NAME}
    PRIVATE
        Classes
        "${COCOS2DX_ROOT_PATH}/cocos/audio/include"
)

if(MSVC)
    target_compile_options(${APP_NAME} PRIVATE /utf-8)
endif()

setup_cocos_app_config(${APP_NAME})

if(WINDOWS)
    cocos_copy_target_dll(${APP_NAME})
endif()

if(LINUX OR WINDOWS)
    cocos_get_resource_path(APP_RES_DIR ${APP_NAME})
    cocos_copy_target_res(${APP_NAME} LINK_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
endif()

endif() # CARDGAME_BUILD_FRONTEND

if(TARGET GameCore)
    add_executable(CardGameCoreDemo src/core_demo.cpp)
    target_link_libraries(CardGameCoreDemo PRIVATE GameCore)
endif()

include(CTest)
if(BUILD_TESTING)
    if(TARGET GameCore)
        add_executable(CardGameCombatTests tests/CombatTests.cpp)
        target_link_libraries(CardGameCombatTests PRIVATE GameCore)

        add_test(NAME CombatBoundaries COMMAND CardGameCombatTests)
        add_test(NAME CoreDemo COMMAND CardGameCoreDemo)
        add_test(NAME AdventureReplayRoundTrip COMMAND CardGameCoreDemo --record
            "${CMAKE_CURRENT_BINARY_DIR}/AdventureRoundTrip.replay")
    endif()

    add_executable(
        UiStateMachineTest
        tests/frontend/UiStateMachineTest.cpp
        Classes/ui/UiStateMachine.cpp
    )
    target_include_directories(UiStateMachineTest PRIVATE Classes)
    target_compile_features(UiStateMachineTest PRIVATE cxx_std_17)
    add_test(NAME UiStateMachineTest COMMAND UiStateMachineTest)

    add_executable(
        MultiplayerMapSessionTest
        tests/frontend/MultiplayerMapSessionTest.cpp
        Classes/ui/demo/MultiplayerMapSession.cpp
    )
    target_include_directories(MultiplayerMapSessionTest PRIVATE Classes)
    target_compile_features(MultiplayerMapSessionTest PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(MultiplayerMapSessionTest PRIVATE /utf-8)
    endif()
    add_test(NAME MultiplayerMapSessionTest COMMAND MultiplayerMapSessionTest)

    add_executable(
        CoopRunSessionTest
        tests/frontend/CoopRunSessionTest.cpp
        Classes/ui/demo/CoopRunSession.cpp
    )
    target_include_directories(CoopRunSessionTest PRIVATE Classes)
    target_compile_features(CoopRunSessionTest PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(CoopRunSessionTest PRIVATE /utf-8)
    endif()
    add_test(NAME CoopRunSessionTest COMMAND CoopRunSessionTest)

    if(TARGET CardGameNetwork)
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
endif()
