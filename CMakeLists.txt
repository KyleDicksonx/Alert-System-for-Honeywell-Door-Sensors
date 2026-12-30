cmake_minimum_required(VERSION 4.3)
project(Doors C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(Doors
        src/main.c
        src/StringViews.c
        includes/main.h
        includes/StringViews.h
)

target_include_directories(Doors PRIVATE includes)
target_link_libraries(Doors PRIVATE rtlsdr)

if(NOT WIN32)
    target_link_libraries(Doors PRIVATE m)
endif()

if(MSVC)
    target_compile_options(Doors PRIVATE /W4 /permissive-)
else()
    target_compile_options(Doors PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
            -Wconversion
            -Wsign-conversion
            -Wformat=2
            -Wcast-qual
            -Wcast-align
            -Wstrict-prototypes
            -Wmissing-prototypes
            -Wold-style-definition
            -Wredundant-decls
            -Wnull-dereference
            -Wdouble-promotion
            -Wundef
            -Wswitch-enum
            -Wvla
    )
endif()