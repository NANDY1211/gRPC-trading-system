cmake_minimum_required(VERSION 3.15)
project(GrpcCppMastery CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use pkg-config to effortlessly locate protobuf and grpc++
find_package(PkgConfig REQUIRED)
pkg_check_modules(PROTOBUF REQUIRED protobuf)
pkg_check_modules(GRPC REQUIRED grpc++)

# Find compilers
find_program(PROTOC protoc REQUIRED)
find_program(GRPC_CPP_PLUGIN grpc_cpp_plugin REQUIRED)

# Define paths for generated files
set(PROTO_FILE "${CMAKE_CURRENT_SOURCE_DIR}/proto/trading.proto")
set(GENERATED_PROTO_DIR "${CMAKE_CURRENT_BINARY_DIR}")

set(PROTO_SRCS "${GENERATED_PROTO_DIR}/trading.pb.cc")
set(PROTO_HDRS "${GENERATED_PROTO_DIR}/trading.pb.h")
set(GRPC_SRCS "${GENERATED_PROTO_DIR}/trading.grpc.pb.cc")
set(GRPC_HDRS "${GENERATED_PROTO_DIR}/trading.grpc.pb.h")

# Custom command to generate C++ code from trading.proto
add_custom_command(
    OUTPUT "${PROTO_SRCS}" "${PROTO_HDRS}" "${GRPC_SRCS}" "${GRPC_HDRS}"
    COMMAND ${PROTOC}
    ARGS --grpc_out="${GENERATED_PROTO_DIR}"
         --cpp_out="${GENERATED_PROTO_DIR}"
         -I "${CMAKE_CURRENT_SOURCE_DIR}/proto"
         --plugin=protoc-gen-grpc="${GRPC_CPP_PLUGIN}"
         "${PROTO_FILE}"
    DEPENDS "${PROTO_FILE}"
)

include_directories("${GENERATED_PROTO_DIR}" ${PROTOBUF_INCLUDE_DIRS} ${GRPC_INCLUDE_DIRS})
link_directories(${PROTOBUF_LIBRARY_DIRS} ${GRPC_LIBRARY_DIRS})

# Build shared library for the generated protobuf code
add_library(trading_proto ${PROTO_SRCS} ${GRPC_SRCS})
target_link_libraries(trading_proto ${GRPC_LIBRARIES} ${PROTOBUF_LIBRARIES})

# 1. Server Executable
add_executable(server src/server.cpp)
target_link_libraries(server trading_proto ${GRPC_LIBRARIES} ${PROTOBUF_LIBRARIES} pthread)

# 2. Client Executable
add_executable(client src/client.cpp)
target_link_libraries(client trading_proto ${GRPC_LIBRARIES} ${PROTOBUF_LIBRARIES} pthread)