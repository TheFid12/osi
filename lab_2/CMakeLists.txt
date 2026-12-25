cmake_minimum_required(VERSION 3.16)

project(lab2 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(lab2_parent
    src/main.c
    src/parent.c
    src/parent.h
)

add_executable(lab2_child
    src/child.c
)

foreach(target lab2_parent lab2_child)
    target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
    target_compile_options(${target} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
    )
endforeach()
