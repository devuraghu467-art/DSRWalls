cmake_minimum_required(VERSION 3.20)
cmake_policy(SET CMP0091 NEW)

# Static MSVC runtime (/MT) eliminates external VC++ Redistributable DLLs while keeping DSRWall.exe under 2 MB
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(DSRWall VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

if(NOT WIN32)
    message(FATAL_ERROR "DSRWall is a native Windows 10/11 DirectX 11 application and requires Windows + MSVC.")
endif()

include(FetchContent)

# Header-only JSON library (v3.12.0 supports CMake 3.5..4.x cleanly)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.12.0
    GIT_SHALLOW    TRUE
)
set(JSON_BuildTests OFF CACHE INTERNAL "")
set(JSON_Install OFF CACHE INTERNAL "")
FetchContent_MakeAvailable(nlohmann_json)

# Dear ImGui for the on-demand Liquid Glass Studio window (unloaded completely when closed to tray)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.91.5
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui_studio STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)
target_include_directories(imgui_studio PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_compile_definitions(imgui_studio PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)
if(MSVC)
    target_compile_options(imgui_studio PRIVATE
        $<$<CONFIG:Release>:/O1 /Os /GL /Gw /Gy>
    )
endif()

# Shared common library (config, IPC framing, telemetry structs)
add_library(dsr_common STATIC
    common/config.cpp
)
target_include_directories(dsr_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(dsr_common PUBLIC nlohmann_json::nlohmann_json)
target_compile_definitions(dsr_common PUBLIC
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
)
if(MSVC)
    target_compile_options(dsr_common PRIVATE
        $<$<CONFIG:Release>:/O1 /Os /GL /Gw /Gy>
    )
endif()

# ==============================================================================
# Single Standalone Executable: DSRWall.exe (< 10 MB download, < 20 MB tray RAM)
# - Ultra-lean D3D11VA wallpaper engine + tray + game-detection auto-stop
# - On-demand Purple Liquid Glass Studio UI (fully unloaded on window close)
# - Embedded HLSL shaders (zero external files required)
# ==============================================================================
add_executable(DSRWall WIN32
    daemon/main.cpp
    daemon/win32_host.cpp
    daemon/mf_decoder.cpp
    daemon/renderer.cpp
    daemon/power_manager.cpp
    daemon/audio_engine.cpp
    daemon/overlay_clock.cpp
    daemon/ipc_server.cpp
    daemon/tray_icon.cpp
    studio/studio_host.cpp
    studio/glass_theme.cpp
    studio/ui_library.cpp
    studio/ui_display_fps.cpp
    studio/ui_editor.cpp
    studio/ui_telemetry.cpp
    studio/ui_automation.cpp
)

target_link_libraries(DSRWall PRIVATE
    dsr_common
    imgui_studio
    d3d11
    dxgi
    d3dcompiler
    mfplat
    mfreadwrite
    mfuuid
    mf
    dwmapi
    shell32
    ole32
    oleaut32
    psapi
    powrprof
    avrt
    shlwapi
    user32
    gdi32
    advapi32
    comdlg32
    windowscodecs
    uxtheme
)

if(MSVC)
    target_compile_options(DSRWall PRIVATE
        /W4 /permissive- /EHsc
        $<$<CONFIG:Release>:/O1 /Os /GL /Gw /Gy>
    )
    target_link_options(DSRWall PRIVATE
        $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>
    )
endif()
