
cmake_minimum_required(VERSION 3.15)

project(spinor
    VERSION 0.0.0
    DESCRIPTION "Spinor R2 firmware"
    LANGUAGES CXX
)

# Enforce C++11
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find Protobuf
find_package(Protobuf REQUIRED)

# Generate C++ sources from .proto files
protobuf_generate_cpp(
    PROTO_SRCS
    PROTO_HDRS
    proto/person.proto
)

# Protobuf library
add_library(proto_messages
    ${PROTO_SRCS}
    ${PROTO_HDRS}
)
target_include_directories(proto_messages
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(proto_messages
    PUBLIC
        protobuf::libprotobuf
)

# protobuf python generation
set(PYTHON_PROTO_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/python/generated"
)

set(PYTHON_PROTO_FILE
    "${PYTHON_PROTO_DIR}/person_pb2.py"
)

add_custom_command(
    OUTPUT "${PYTHON_PROTO_FILE}"

    COMMAND
        "${CMAKE_COMMAND}" -E make_directory
        "${PYTHON_PROTO_DIR}"

    COMMAND
        $<TARGET_FILE:protobuf::protoc>
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}/proto"
        "--python_out=${PYTHON_PROTO_DIR}"
        "person.proto"

    DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/proto/person.proto"

    COMMENT "Generating Python Protobuf bindings"

    VERBATIM
)

add_custom_target(generate-python-protobuf ALL
    DEPENDS "${PYTHON_PROTO_FILE}"
)

# Executable
add_executable(spinor-cli
    src/main.cpp
    ${PROTO_SRCS}
    ${PROTO_HDRS}
)

# link protobuf output library
target_link_libraries(spinor-cli
    PRIVATE
        proto_messages
)

# Output executable to project root
set_target_properties(spinor-cli PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}"
)

# Enable testing
include(CTest)

if(BUILD_TESTING)
    # Download GoogleTest
    include(FetchContent)

    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0
    )

    FetchContent_MakeAvailable(googletest)

    # Add test subdirectory
    add_subdirectory(test)
endif()