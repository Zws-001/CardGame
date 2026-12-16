cmake_minimum_required(VERSION 3.20)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT
        "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>"
        CACHE STRING "MSVC debug information format")
endif()

set(APP_NAME CardGame)
project(${APP_NAME} LANGUAGES CXX)


option(CARDGAME_BUILD_CORE "Build the pure C++ game core and its tests" ON)
option(CARDGAME_BUILD_NETWORK "Build the network module and its tests" ON)
option(CARDGAME_BUILD_FRONTEND "Build the Cocos2d-x game frontend" ON)
function(cardgame_require_cxx17 target)
    target_compile_features(${target} PRIVATE cxx_std_17)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
endfunction()

find_package(nlohmann_json CONFIG QUIET)
if(NOT TARGET nlohmann_json::nlohmann_json)
    add_library(nlohmann_json_fallback INTERFACE)
    target_include_directories(
        nlohmann_json_fallback
        INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
    )
    add_library(nlohmann_json::nlohmann_json ALIAS nlohmann_json_fallback)
endif()

find_package(asio CONFIG QUIET)
if(NOT TARGET asio::asio)
    add_library(asio_fallback INTERFACE)
    target_include_directories(
        asio_fallback
        INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/asio/include"
    )
    target_compile_definitions(
        asio_fallback
        INTERFACE ASIO_STANDALONE ASIO_NO_DEPRECATED
    )
    if(WIN32)
        target_link_libraries(asio_fallback INTERFACE ws2_32 mswsock)
    endif()
    add_library(asio::asio ALIAS asio_fallback)
endif()

if(CARDGAME_BUILD_CORE)
    add_library(GameCore
        src/application/LocalBattleGateway.cpp
        src/application/FrontendBattleFixture.cpp
        src/core/BattleEngine.cpp
        src/core/GameplayData.cpp
        src/core/ShopSystem.cpp
        src/core/PotionSystem.cpp
        src/core/CooperativeAdventure.cpp
        src/core/AdventureController.cpp
        src/core/HostBattleSession.cpp
        src/core/replay/AdventureReplay.cpp
        src/core/replay/AdventureHistory.cpp
    )
    target_include_directories(GameCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(GameCore PRIVATE nlohmann_json::nlohmann_json)

    configure_file(data/cardgame.json data/cardgame.json COPYONLY)
endif()

if(CARDGAME_BUILD_NETWORK)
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

        add_library(CardGameBattleBackend
            src/core/NetworkBattleBackend.cpp
            src/core/replay/CooperativeHistory.cpp
            src/application/RemoteBattleGateway.cpp
        )
        target_link_libraries(CardGameBattleBackend PUBLIC GameCore CardGameNetwork)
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
    Classes/ui/scenes/ShopScene.cpp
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
    Classes/ui/runtime/AdventureRuntime.cpp
    Classes/ui/runtime/CoopNetworkRuntime.cpp
    Classes/ui/widgets/CardView.cpp
    Classes/ui/widgets/BattleCardView.cpp
    Classes/ui/widgets/CardGridPanel.cpp
    Classes/ui/widgets/RelicSelectionPanel.cpp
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
    Classes/ui/scenes/ShopScene.h
    Classes/ui/scenes/RestSiteScene.h
    Classes/ui/scenes/TreasureScene.h
    Classes/ui/scenes/EventScene.h
    Classes/ui/SceneNavigator.h
    Classes/ui/BattleRoomInfo.h
    Classes/ui/CardPresentation.h
    Classes/ui/RelicPresentation.h
    Classes/ui/UiFactory.h
    Classes/ui/UiTheme.h
    Classes/ui/UiStateMachine.h
    Classes/ui/assets/AssetLibrary.h
    Classes/ui/demo/AdventureSession.h
    Classes/ui/demo/CoopRunSession.h
    Classes/ui/demo/DemoData.h
    Classes/ui/demo/MultiplayerMapSession.h
    Classes/ui/runtime/AdventureRuntime.h
    Classes/ui/runtime/CoopNetworkRuntime.h
    Classes/ui/widgets/CardView.h
    Classes/ui/widgets/BattleCardView.h
    Classes/ui/widgets/CardGridPanel.h
    Classes/ui/widgets/RelicSelectionPanel.h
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
if(WIN32)
    target_link_libraries(${APP_NAME} PRIVATE iphlpapi)
endif()
if(TARGET GameCore)
    target_link_libraries(${APP_NAME} PRIVATE GameCore)
endif()
if(TARGET CardGameBattleBackend)
    target_link_libraries(${APP_NAME} PRIVATE CardGameBattleBackend)
elseif(TARGET CardGameNetwork)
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
    add_custom_command(
        TARGET ${APP_NAME}
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:${APP_NAME}>/Resources/data"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/data/cardgame.json"
            "$<TARGET_FILE_DIR:${APP_NAME}>/Resources/data/cardgame.json"
        COMMENT "Copying gameplay data for the standalone client"
    )
endif()

if(LINUX OR WINDOWS)
    cocos_get_resource_path(APP_RES_DIR ${APP_NAME})
    cocos_copy_target_res(${APP_NAME} LINK_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
endif()

endif() # CARDGAME_BUILD_FRONTEND

if(TARGET GameCore)
    add_executable(CardGameCoreDemo src/core_demo.cpp)
    target_link_libraries(CardGameCoreDemo PRIVATE GameCore)
    cardgame_require_cxx17(CardGameCoreDemo)
endif()

include(CTest)
if(BUILD_TESTING)
    if(TARGET GameCore)
        set(rollback_core GameCore)
        if(MSVC)
            # Keep the production library free of active fault injection.
            get_target_property(core_sources GameCore SOURCES)
            add_library(RollbackTestCore STATIC ${core_sources})
            target_include_directories(RollbackTestCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
            target_link_libraries(RollbackTestCore PRIVATE nlohmann_json::nlohmann_json)
            target_compile_definitions(RollbackTestCore PUBLIC CARDGAME_TEST_FAULTS)
            cardgame_require_cxx17(RollbackTestCore)
            set(rollback_core RollbackTestCore)
        endif()
        add_executable(CooperativeAdventureTest tests/CooperativeAdventureTest.cpp)
        target_link_libraries(CooperativeAdventureTest PRIVATE ${rollback_core})
        cardgame_require_cxx17(CooperativeAdventureTest)
        add_test(NAME CooperativeAdventureTest COMMAND CooperativeAdventureTest)

        add_executable(ShopPotionTest tests/ShopPotionTest.cpp)
        target_link_libraries(ShopPotionTest PRIVATE GameCore)
        cardgame_require_cxx17(ShopPotionTest)
        add_test(NAME ShopPotionTest COMMAND ShopPotionTest)

        add_executable(CardGameCombatTests tests/CombatTests.cpp)
        target_link_libraries(CardGameCombatTests PRIVATE ${rollback_core})
        cardgame_require_cxx17(CardGameCombatTests)

        add_executable(FrontendGatewayTest tests/FrontendGatewayTest.cpp)
        if(MSVC)
            target_compile_options(FrontendGatewayTest PRIVATE /utf-8)
        endif()
        target_link_libraries(FrontendGatewayTest PRIVATE GameCore)
        cardgame_require_cxx17(FrontendGatewayTest)
        add_test(NAME FrontendGatewayTest COMMAND FrontendGatewayTest)
        add_test(NAME CombatBoundaries COMMAND CardGameCombatTests)
        add_test(NAME CoreDemo COMMAND CardGameCoreDemo)
        add_test(NAME AdventureReplayRoundTrip COMMAND CardGameCoreDemo --record
            "${CMAKE_CURRENT_BINARY_DIR}/AdventureRoundTrip.replay")
        add_test(NAME AdventureHistoryTest COMMAND CardGameCoreDemo --history-test
            "${CMAKE_CURRENT_BINARY_DIR}/AdventureHistoryTest")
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
        cardgame_require_cxx17(JsonCheck)

        add_executable(AsioCheck tests/network/AsioCheck.cpp)
        target_link_libraries(AsioCheck PRIVATE CardGameNetwork)
        cardgame_require_cxx17(AsioCheck)

        add_executable(TcpSessionLoopbackTest tests/network/TcpSessionLoopbackTest.cpp)
        target_link_libraries(TcpSessionLoopbackTest PRIVATE CardGameNetwork)
        cardgame_require_cxx17(TcpSessionLoopbackTest)

        add_executable(NetworkFlowTest tests/network/NetworkFlowTest.cpp)
        target_link_libraries(NetworkFlowTest PRIVATE CardGameNetwork)
        cardgame_require_cxx17(NetworkFlowTest)

        if(TARGET CardGameBattleBackend)
            add_executable(CooperativeChapterOfflineTest tests/CooperativeChapterOfflineTest.cpp)
            target_link_libraries(CooperativeChapterOfflineTest PRIVATE CardGameBattleBackend)
            cardgame_require_cxx17(CooperativeChapterOfflineTest)
            add_test(NAME CooperativeChapterOfflineTest COMMAND CooperativeChapterOfflineTest)

            add_executable(CoreNetworkFlowTest tests/network/CoreNetworkFlowTest.cpp)
            target_link_libraries(CoreNetworkFlowTest PRIVATE CardGameBattleBackend)
            cardgame_require_cxx17(CoreNetworkFlowTest)
            add_test(NAME DelayedTurnOffline COMMAND CoreNetworkFlowTest --offline-turn)
            add_test(NAME CoreNetworkFlowTest COMMAND CoreNetworkFlowTest)
            set_tests_properties(CoreNetworkFlowTest PROPERTIES TIMEOUT 30)
        endif()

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
