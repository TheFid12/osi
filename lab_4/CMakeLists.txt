cmake_minimum_required(VERSION 3.16)

project(lab4_sum LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(lab4_parent
    src/parent.c
)

add_executable(lab4_child
    src/child.c
)

foreach(target lab4_parent lab4_child)
    target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
endforeach()
