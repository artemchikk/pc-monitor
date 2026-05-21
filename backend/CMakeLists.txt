cmake_minimum_required(VERSION 3.16)
project(pc-monitor CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE    OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE  OFF CACHE BOOL "" FORCE)

FetchContent_Declare(httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG v0.15.3)
FetchContent_MakeAvailable(httplib)

add_executable(pc-monitor
    main.cpp
    monitor.cpp)
target_link_libraries(pc-monitor PRIVATE
    httplib::httplib)

find_package(Threads REQUIRED)
target_link_libraries(pc-monitor PRIVATE Threads::Threads)
