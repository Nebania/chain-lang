
cmake_minimum_required(VERSION 3.20)

project(chainlang LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

option(CHAIN_DISABLE_WEBVIEW "Disable WebView support" OFF)

# --------------------------------------------------
# Dependencies
# --------------------------------------------------

set(FASTMCPP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FASTMCPP_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(FASTMCPP_BUILD_CLI OFF CACHE BOOL "" FORCE)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(PLATFORM Desktop CACHE STRING "" FORCE)

FetchContent_Declare(
    mcp-cpp
    GIT_REPOSITORY https://github.com/0xeb/fastmcpp.git
    GIT_TAG v4.2.11.0
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(mcp-cpp raylib)

if(NOT TARGET fastmcpp_core)
    message(FATAL_ERROR "FastMCPP did not provide fastmcpp_core")
endif()

# --------------------------------------------------
# ChainLang sources
# --------------------------------------------------

file(GLOB_RECURSE CHAINLANG_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

# link_webview.cpp is built separately.
list(FILTER CHAINLANG_SOURCES EXCLUDE REGEX
    ".*/link_webview\\.cpp$"
)

# --------------------------------------------------
# Platform configuration
# --------------------------------------------------

set(PLATFORM_LIBS)

if(WIN32)

    add_compile_definitions(
        WEBVIEW_WINAPI
        WEBVIEW_EDGE=1
        WEBVIEW_STATIC
    )

    list(APPEND PLATFORM_LIBS
        ole32
        oleaut32
        comctl32
        shlwapi
        version
        uuid
        advapi32
        ws2_32
        opengl32
        gdi32
        winmm
    )

    # WebView2Loader import library.
    if(NOT CHAIN_DISABLE_WEBVIEW)

        find_library(WEBVIEW2LOADER_LIBRARY
            NAMES webview2loader
            PATHS
                "${CMAKE_CURRENT_SOURCE_DIR}/lib/win_x86_64"
            REQUIRED
        )

        list(APPEND PLATFORM_LIBS
            "${WEBVIEW2LOADER_LIBRARY}"
        )

    endif()

    # FastMCPP requires Winsock on Windows.
    target_link_libraries(fastmcpp_core PUBLIC ws2_32)

elseif(UNIX AND NOT APPLE)

    if(NOT CHAIN_DISABLE_WEBVIEW)

        find_package(PkgConfig REQUIRED)

        pkg_check_modules(
            WEBKIT
            REQUIRED
            IMPORTED_TARGET
            webkit2gtk-4.1
        )

        list(APPEND PLATFORM_LIBS
            PkgConfig::WEBKIT
        )

    endif()

    list(APPEND PLATFORM_LIBS
        stdc++fs
        pthread
        dl
        m
    )

else()

    message(FATAL_ERROR "Unsupported platform")

endif()

# --------------------------------------------------
# WebView library
# --------------------------------------------------

if(CHAIN_DISABLE_WEBVIEW)

    add_compile_definitions(CHAIN_DISABLE_WEBVIEW)

else()

    add_library(link_webview STATIC
        src/link_webview.cpp
    )

    target_include_directories(link_webview PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )

    if(WIN32)
        target_link_libraries(link_webview PRIVATE
            ${PLATFORM_LIBS}
        )
    else()
        target_link_libraries(link_webview PRIVATE
            PkgConfig::WEBKIT
        )
    endif()

endif()

# --------------------------------------------------
# ChainLang executable
# --------------------------------------------------

add_executable(chainlang
    ${CHAINLANG_SOURCES}
)

target_include_directories(chainlang PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(chainlang PRIVATE
    fastmcpp_core
    raylib
    ${PLATFORM_LIBS}
)

if(NOT CHAIN_DISABLE_WEBVIEW)
    target_link_libraries(chainlang PRIVATE
        link_webview
    )
endif()

# --------------------------------------------------
# Windows executable settings
# --------------------------------------------------

if(WIN32)
    set_target_properties(chainlang PROPERTIES
        WIN32_EXECUTABLE FALSE
    )
endif()

message(STATUS "ChainLang configuration:")
message(STATUS "  FastMCPP: enabled")
message(STATUS "  Raylib: 5.5")
message(STATUS "  WebView: ${CHAIN_DISABLE_WEBVIEW}")
