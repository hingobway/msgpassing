
set(PROJ_NAME civetweb)
set(PROJ_DIR ${CMAKE_CURRENT_LIST_DIR}/${PROJ_NAME})

add_library(${PROJ_NAME} STATIC)

target_sources(${PROJ_NAME} PRIVATE
  ${PROJ_DIR}/src/civetweb.c
  ${PROJ_DIR}/src/CivetServer.cpp
)
target_include_directories(${PROJ_NAME} PUBLIC
  ${PROJ_DIR}/include
)
target_compile_definitions(${PROJ_NAME} PUBLIC
  USE_WEBSOCKET NO_SSL NO_CGI NO_FILES NO_FILESYSTEM
)
