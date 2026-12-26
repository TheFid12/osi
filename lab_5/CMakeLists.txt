cmake_minimum_required(VERSION 3.16)

project(lab5_dynamic_libraries LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(implementation1 SHARED
    src/integral_rectangles.c
    src/primecount_naive.c)
add_library(implementation2 SHARED
    src/integral_trapezoid.c
    src/primecount_sieve.c)

target_include_directories(implementation1 PUBLIC include)
target_include_directories(implementation2 PUBLIC include)
target_link_libraries(implementation1 PRIVATE m)
target_link_libraries(implementation2 PRIVATE m)

add_executable(linked_app src/program1_main.c src/cli.c)
target_include_directories(linked_app PRIVATE include src)
target_link_libraries(linked_app PRIVATE implementation1 m)
set_target_properties(linked_app PROPERTIES BUILD_RPATH "$ORIGIN")

add_executable(runtime_app src/program2_main.c src/cli.c)
target_include_directories(runtime_app PRIVATE include src)
target_link_libraries(runtime_app PRIVATE ${CMAKE_DL_LIBS} m)

foreach(target implementation1 implementation2 linked_app runtime_app)
    target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
endforeach()
