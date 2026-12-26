cmake_minimum_required(VERSION 3.22.1)
project("s2cheat")

add_library(s2cheat SHARED native-lib.cpp)

target_link_libraries(s2cheat
    android
    log
)
