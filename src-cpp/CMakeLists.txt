cmake_minimum_required(VERSION 3.22)

project(msgpassing)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED TRUE)
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

add_subdirectory(extern/protobuf)
add_subdirectory(extern/civetweb)

add_executable(${PROJECT_NAME})

if(NOT MSVC)
  target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra)
endif()

target_sources(${PROJECT_NAME} PRIVATE
  ${CMAKE_CURRENT_LIST_DIR}/src/main.cpp
  ${CMAKE_CURRENT_LIST_DIR}/src/ws.cpp
  ${CMAKE_CURRENT_LIST_DIR}/src/msg_q.cpp
  ${CMAKE_CURRENT_LIST_DIR}/src/msg_handler.cpp
)

target_link_libraries(${PROJECT_NAME} PRIVATE
  proto_gen civetweb
)

target_include_directories(${PROJECT_NAME} PRIVATE
  ${CMAKE_CURRENT_LIST_DIR}
)
