cmake_minimum_required(VERSION 3.16)

project(SimpleHttpServerCpp VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(SimpleHttpServer
    src/main.cpp
    src/http_server.cpp
)

target_include_directories(SimpleHttpServer PRIVATE src)

if(WIN32)
    target_link_libraries(SimpleHttpServer PRIVATE ws2_32)
    # Force MSVC to treat sources as UTF-8 and use a UTF-8 execution charset
    target_compile_options(SimpleHttpServer PRIVATE /utf-8)
endif()

install(TARGETS SimpleHttpServer RUNTIME DESTINATION bin)

