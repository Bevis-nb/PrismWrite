cmake_minimum_required(VERSION 3.21)
project(ZhixuDesktop VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Core Network)
add_subdirectory(../qt-core qt-core-build)

add_executable(zhixu-desktop src/main.cpp)
target_link_libraries(zhixu-desktop PRIVATE Qt6::Widgets zhixu_api_client)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
    add_executable(test_chatcompletionclient ../qt-core/tests/test_chatcompletionclient.cpp)
    target_link_libraries(test_chatcompletionclient PRIVATE zhixu_api_client Qt6::Test Qt6::Network)
    add_test(NAME chatcompletionclient COMMAND test_chatcompletionclient)
endif()
