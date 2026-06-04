# load protobuf library
include(${CMAKE_CURRENT_LIST_DIR}/proto_opts.cmake)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/protobuf)

# ------------------------------------------

# local proto lib with our types
add_library(proto_gen)

file(GLOB_RECURSE LOC_PROTO_SRC CONFIGURE_DEPENDS
  "${CMAKE_HOME_DIRECTORY}/protos/**/*.cc"
)
target_sources(proto_gen PRIVATE
  ${LOC_PROTO_SRC}
)
target_include_directories(proto_gen PUBLIC
  ${CMAKE_HOME_DIRECTORY}/protos
)
target_link_libraries(proto_gen PUBLIC
  protobuf::libprotobuf
)
