cmake_minimum_required(VERSION 3.20)
project(DSRWall VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "DSRWall is a native Windows 10/11 DirectX 11 application and requires Windows + MSVC.")
endif()

include(FetchContent)

# Header-only JSON library (zero runtime background footprint)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE
)
set(JSON_BuildTests OFF CACHE INTERNAL "")
set(JSON_Install OFF CACHE INTERNAL "")
FetchContent_MakeAvailable(nlohmann_json)

# Dear ImGui ONLY for DSRWallStudio.exe (never linked into DSRWallDaemon.exe)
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

# ==============================================================================
# 1. DSRWallDaemon.exe — Ultra-Lean (<20 MB RAM) Headless Playback Engine
# ==============================================================================
add_executable(DSRWallDaemon WIN32
    daemon/main.cpp
    daemon/win32_host.cpp
    daemon/mf_decoder.cpp
    daemon/renderer.cpp
    daemon/power_manager.cpp
    daemon/audio_engine.cpp
    daemon/overlay_clock.cpp
    daemon/ipc_server.cpp
    daemon/tray_icon.cpp
)

target_link_libraries(DSRWallDaemon PRIVATE
    dsr_common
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
    windowscodecs
    uxtheme
)

if(MSVC)
    target_compile_options(DSRWallDaemon PRIVATE
        /W4 /permissive- /EHsc
        $<$<CONFIG:Release>:/O2 /Os /GL /Gw /Gy>
    )
    target_link_options(DSRWallDaemon PRIVATE
        /MANIFEST:EMBED
        "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/common/dpi_manifest.xml"
        $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>
    )
endif()

# ==============================================================================
# 2. DSRWallStudio.exe — Purple Liquid Glass SaaS Animated UI (0 MB when closed)
# ==============================================================================
add_executable(DSRWallStudio WIN32
    studio/main.cpp
    studio/glass_theme.cpp
    studio/ui_library.cpp
    studio/ui_display_fps.cpp
    studio/ui_editor.cpp
    studio/ui_telemetry.cpp
    studio/ui_automation.cpp
    studio/ipc_client.cpp
)

target_link_libraries(DSRWallStudio PRIVATE
    dsr_common
    imgui_studio
    d3d11
    dxgi
    d3dcompiler
    dwmapi
    shell32
    ole32
    oleaut32
    psapi
    shlwapi
    user32
    gdi32
    advapi32
    comdlg32
    windowscodecs
    uxtheme
    mfplat
    mfreadwrite
    mfuuid
)

if(MSVC)
    target_compile_options(DSRWallStudio PRIVATE
        /W4 /permissive- /EHsc
        $<$<CONFIG:Release>:/O2 /GL /Gw /Gy>
    )
    target_link_options(DSRWallStudio PRIVATE
        /MANIFEST:EMBED
        "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/common/dpi_manifest.xml"
        $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>
    )
endif()

# Copy HLSL shaders next to built executables
add_custom_command(TARGET DSRWallDaemon POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:DSRWallDaemon>/shaders"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/wallpaper_vs.hlsl"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/wallpaper_ps.hlsl"
        "$<TARGET_FILE_DIR:DSRWallDaemon>/shaders/"
)
