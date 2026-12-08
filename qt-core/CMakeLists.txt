cmake_minimum_required(VERSION 3.21)
project(ZhixuQtCore VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Network)

add_library(zhixu_api_client
    src/chatcompletionclient.cpp
    include/zhixu/chatcompletionclient.h
)
target_include_directories(zhixu_api_client PUBLIC include)
target_link_libraries(zhixu_api_client PUBLIC Qt6::Core Qt6::Network)
target_compile_features(zhixu_api_client PUBLIC cxx_std_17)
