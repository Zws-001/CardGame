
cmake_minimum_required(VERSION 3.20)

project(CardGame LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(CardGame
    src/main.cpp
)

target_include_directories(CardGame
    PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)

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
endif()
