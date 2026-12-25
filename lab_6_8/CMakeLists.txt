cmake_minimum_required(VERSION 3.16)

project(lab6_8_variant38 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBZMQ REQUIRED libzmq)

add_executable(lab6_8_variant38
    src/common.cpp
    src/controller.cpp
    src/main.cpp
    src/worker.cpp
)
target_include_directories(lab6_8_variant38 PRIVATE ${LIBZMQ_INCLUDE_DIRS})
target_link_directories(lab6_8_variant38 PRIVATE ${LIBZMQ_LIBRARY_DIRS})
target_link_libraries(lab6_8_variant38 PRIVATE ${LIBZMQ_LIBRARIES} pthread)
target_compile_options(lab6_8_variant38 PRIVATE -Wall -Wextra -Wpedantic -Werror)
