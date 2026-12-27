cmake_minimum_required(VERSION 3.15 FATAL_ERROR)

# Debug or Release
# set(CMAKE_BUILD_TYPE Release)

project(spinor-test VERSION 0.0 LANGUAGES CXX C) #ASM
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED 11)

# compile_commands.json exported for clangd LSP
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(spinor-test 
    src/test/controller_sitl_test.cpp
    src/test/pmsm_sim.cpp
    src/pmsm_controller.cpp

    # src/test/serdes_test.cpp
)
target_include_directories(spinor-test PRIVATE 
    src/
)

# doctest: unit testing framework
include(FetchContent)
set(DOCTEST_VERSION v2.4.11)
FetchContent_Declare(doctest
    URL  https://raw.githubusercontent.com/doctest/doctest/${DOCTEST_VERSION}/doctest/doctest.h
    DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_MakeAvailable(doctest)
add_library(doctest INTERFACE)
target_include_directories(doctest INTERFACE 
    ${doctest_SOURCE_DIR}
)
target_link_libraries(spinor-test PRIVATE doctest)

# # libcanard: Cyphal transport layer for CAN
# FetchContent_Declare(libcanard
#     GIT_REPOSITORY https://github.com/OpenCyphal/libcanard.git
#     GIT_TAG v4.0.0
# )
# FetchContent_MakeAvailable(libcanard)
# add_library(libcanard STATIC
#     ${libcanard_SOURCE_DIR}/libcanard/canard.c
# )
# target_include_directories(libcanard
#     PUBLIC
#         ${libcanard_SOURCE_DIR}/libcanard
#     PRIVATE
#         ${libcanard_SOURCE_DIR}/lib/cavl2
# )
# target_link_libraries(spinor-test PRIVATE libcanard)

# # o1heap: embedded heap allocator (injected dependency of libcanard)
# FetchContent_Declare(o1heap
#     GIT_REPOSITORY https://github.com/pavel-kirienko/o1heap.git
#     GIT_TAG 3.0.0
#     SOURCE_SUBDIR o1heap
# )
# FetchContent_MakeAvailable(o1heap)
# add_library(o1heap STATIC
#     ${o1heap_SOURCE_DIR}/o1heap/o1heap.c
# )
# target_include_directories(o1heap PUBLIC
#     ${o1heap_SOURCE_DIR}/o1heap
# )
# target_link_libraries(spinor-test PRIVATE o1heap)