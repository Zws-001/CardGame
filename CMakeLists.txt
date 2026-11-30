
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
