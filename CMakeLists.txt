cmake_minimum_required(VERSION 3.16)
project(minimta LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ENABLE_ASAN "Build with AddressSanitizer and UBSan" ON)

add_library(net_io STATIC src/net_io.cpp)
target_include_directories(net_io PUBLIC include)

add_executable(minimta src/server.cpp src/smtp.cpp src/maildir.cpp)
target_include_directories(minimta PRIVATE include)
target_link_libraries(minimta PRIVATE net_io)

add_executable(minimta_client src/client.cpp)
target_link_libraries(minimta_client PRIVATE net_io)



foreach(target net_io minimta minimta_client)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(ENABLE_ASAN)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endforeach()
