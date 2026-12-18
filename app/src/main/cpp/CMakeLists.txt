cmake_minimum_required(VERSION 3.22.1)
project(raymob LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# منع تحويل التحذيرات إلى أخطاء (مثل تحذيرات NDK 25 داخل raylib)
string(REPLACE "-Werror" "" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
string(REPLACE "-Werror" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")

# مسار raylib المدمج داخل المشروع (عدّله إذا كان مختلفًا في مستودعك)
set(RAYLIB_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/raylib")

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)

if(EXISTS "${RAYLIB_SRC_DIR}/CMakeLists.txt")
    add_subdirectory("${RAYLIB_SRC_DIR}" raylib_build)
endif()

# ملفات اللعبة
add_library(raymob SHARED
    main.cpp
)

target_include_directories(raymob PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${RAYLIB_SRC_DIR}/src"
)

target_compile_definitions(raymob PRIVATE
    PLATFORM_ANDROID
    GRAPHICS_API_OPENGL_ES2
)

if(TARGET raylib)
    target_compile_definitions(raylib PRIVATE
        PLATFORM_ANDROID
        GRAPHICS_API_OPENGL_ES2
    )
    target_link_libraries(raymob PRIVATE raylib)
endif()

find_library(log-lib log)
find_library(android-lib android)
find_library(egl-lib EGL)
find_library(glesv2-lib GLESv2)
find_library(opensles-lib OpenSLES)

target_link_libraries(raymob PRIVATE
    ${log-lib}
    ${android-lib}
    ${egl-lib}
    ${glesv2-lib}
    ${opensles-lib}
    m
)
