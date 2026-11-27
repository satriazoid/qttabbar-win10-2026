cmake_minimum_required(VERSION 3.15)
project(QTTabBarLite LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
add_executable(QTTabBarLite src/QTTabBarLite.cpp)
target_link_libraries(QTTabBarLite msvcrt winapi)
target_compile_features(QTTabBarLite PRIVATE cxx_std_17)
