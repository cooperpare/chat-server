cmake_minimum_required(VERSION 3.16)

project(ChatServer)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(USE_TLS OFF)

add_subdirectory(IXWebSocket)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin")

add_executable(chat_server main.cpp server.cpp)

target_link_libraries(chat_server PRIVATE ixwebsocket)