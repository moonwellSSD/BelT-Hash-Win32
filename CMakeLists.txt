cmake_minimum_required(VERSION 3.16)
project(WinBelTFree VERSION 1.0 LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(WinBelTFree WIN32
    src/main.cpp
    src/app_window.cpp
    src/belt_hash.cpp
    src/file_utils.cpp
    resources/resource.rc
)

target_include_directories(WinBelTFree PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/resources
)

target_compile_definitions(WinBelTFree PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
)

target_link_libraries(WinBelTFree PRIVATE
    comctl32
    comdlg32
    shell32
    msimg32
    gdi32
)

if(MINGW)
    target_link_options(WinBelTFree PRIVATE
        -static
        -static-libgcc
        -static-libstdc++
        -mwindows
    )
endif()

if(MSVC)
    target_compile_options(WinBelTFree PRIVATE /W3 /utf-8)
endif()