cmake_minimum_required(VERSION 3.20)
project(KTMBrokenMeter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

# Pull Raylib 5.5 automatically (lightweight C/OpenGL graphics & audio)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

if(EMSCRIPTEN)
    set(PLATFORM "Web" CACHE STRING "" FORCE)
    set(GRAPHICS "GRAPHICS_API_OPENGL_ES3" CACHE STRING "" FORCE)
endif()

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(raylib)

add_executable(KTMBrokenMeter
    src/main.cpp
    src/renderer.cpp
    src/assets.cpp
    src/audio.cpp
    src/city_map.cpp
    src/vehicle.cpp
    src/player.cpp
    src/mission.cpp
    src/hud.cpp
    src/save.cpp
)

target_include_directories(KTMBrokenMeter PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(KTMBrokenMeter PRIVATE raylib)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT EMSCRIPTEN)
    # -Og preserves full GDB/CLion debugging experience while avoiding catastrophic -O0 STL overhead
    target_compile_options(KTMBrokenMeter PRIVATE
        $<$<CONFIG:Debug>:-Og>
        $<$<CONFIG:RelWithDebInfo>:-O2>
        $<$<CONFIG:Release>:-O3>
    )
endif()

if(EMSCRIPTEN)
    set_target_properties(KTMBrokenMeter PROPERTIES SUFFIX ".html")
    target_link_options(KTMBrokenMeter PRIVATE
        "-sUSE_GLFW=3"
        "-sFULL_ES3=1"
        "-sMIN_WEBGL_VERSION=2"
        "-sMAX_WEBGL_VERSION=2"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sINITIAL_MEMORY=268435456"
        "-sMAXIMUM_MEMORY=2147483648"
        "-sSTACK_SIZE=4194304"
        "-sEXPORTED_RUNTIME_METHODS=['ccall','HEAPF32','FS']"
        "--preload-file" "${CMAKE_CURRENT_SOURCE_DIR}/assets@/assets"
        "--shell-file" "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
    )
elseif(UNIX AND NOT APPLE)
    target_link_libraries(KTMBrokenMeter PRIVATE m pthread dl rt X11)
endif()

if(NOT EMSCRIPTEN)
    # Copy assets next to the executable so running from CLion or build dir always finds maps
    add_custom_command(TARGET KTMBrokenMeter POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:KTMBrokenMeter>/assets
    )
endif()
