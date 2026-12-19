cmake_minimum_required(VERSION 3.16)
project(minimta LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(minimta src/server.cpp)
add_executable(minimta_client src/client.cpp)

target_compile_options(minimta PRIVATE -Wall -Wextra -Wpedantic)

option(ENABLE_ASAN "Built with AddressSanitizer and UBSan" ON)

foreach(target minimta minimta_client)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(ENABLE_ASAN)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endforeach()
