
cmake_minimum_required(VERSION 3.16)

project(chainlang LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# FastMCP configuration
set(FASTMCPP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FASTMCPP_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(FASTMCPP_BUILD_CLI OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    mcp-cpp
    GIT_REPOSITORY https://github.com/0xeb/fastmcpp.git
    GIT_TAG v4.2.11.0
    GIT_SHALLOW TRUE
)
FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 6.2
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(mcp-cpp raylib)

# Collect all ChainLang source files
file(GLOB_RECURSE CHAINLANG_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

# Windows / Linux configuration
if(WIN32)
    add_compile_definitions(WEBVIEW_WINAPI)

    if(TARGET fastmcpp_core)
        target_link_libraries(fastmcpp_core PUBLIC ws2_32)
    endif()

    set(PLATFORM_LIBS
        ole32
        comctl32
        shlwapi
        version
        ws2_32
    )
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(WEBKIT REQUIRED webkit2gtk-4.0)

    set(PLATFORM_LIBS
        ${WEBKIT_LIBRARIES}
        stdc++fs
    )
endif()

# ChainLang executable
add_executable(chainlang
    ${CHAINLANG_SOURCES}
)

target_include_directories(chainlang PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# WebView library
add_library(link_webview STATIC
    src/link_webview.cpp
)

target_include_directories(link_webview PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(link_webview PRIVATE
    ${PLATFORM_LIBS}
)

# Link project dependencies
target_link_libraries(chainlang PRIVATE
    link_webview
    fastmcpp_core
    raylib
    ${PLATFORM_LIBS}
)
