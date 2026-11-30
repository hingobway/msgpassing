# load protobuf library
include(${CMAKE_CURRENT_LIST_DIR}/proto_opts.cmake)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/protobuf)

# ------------------------------------------

# local proto lib with our types
add_library(proto_gen STATIC)

file(GLOB_RECURSE LOC_PROTO_SRC CONFIGURE_DEPENDS
  "${CMAKE_HOME_DIRECTORY}/src-cpp/protos/**/*.cc"
)
target_sources(proto_gen PRIVATE
  ${LOC_PROTO_SRC}
)
target_include_directories(proto_gen PRIVATE
  ${CMAKE_HOME_DIRECTORY}/src-cpp/protos
)
target_link_libraries(proto_gen PUBLIC
  protobuf::libprotobuf
)

if(NOT MSVC)
  target_compile_options(proto_gen PRIVATE -w)
endif()
