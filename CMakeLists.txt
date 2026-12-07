cmake_minimum_required(VERSION 3.16)
project(IcyThrone LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(game main.cpp)

# Отдельный графический интерфейс собирается только по запросу и не меняет терминальную игру.
option(BUILD_WINDOW_GAME "Build the SFML graphical version" OFF)
if(BUILD_WINDOW_GAME)
    find_package(SFML 3 REQUIRED COMPONENTS Graphics)
    add_executable(game_window window_main.cpp)
    target_link_libraries(game_window PRIVATE SFML::Graphics)
endif()
