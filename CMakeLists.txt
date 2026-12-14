cmake_minimum_required(VERSION 3.24)
project(Ermarin LANGUAGES C CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Use a separate build directory, e.g. cmake -S . -B build")
endif()
if(NOT WIN32 OR NOT MSVC)
    message(FATAL_ERROR "The game currently requires Windows with MSVC or clang-cl (GDI/WIC/Win32). GLFW itself is portable.")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build static libraries" FORCE)
set(GLFW_LIBRARY_TYPE STATIC CACHE STRING "Static GLFW" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(USE_MSVC_RUNTIME_LIBRARY_DLL OFF CACHE BOOL "" FORCE)
add_subdirectory(SimpleGame/Dependencies/glfw EXCLUDE_FROM_ALL)

add_library(game_glew STATIC SimpleGame/Dependencies/glew/src/glew.c)
target_include_directories(game_glew PUBLIC SimpleGame/Dependencies/glew/include)
target_compile_definitions(game_glew PUBLIC GLEW_STATIC GLEW_NO_GLU PRIVATE _CRT_SECURE_NO_WARNINGS)
target_link_libraries(game_glew PUBLIC opengl32)

add_executable(SimpleGame
    SimpleGame/Renderer.cpp
    SimpleGame/TextureAtlas.cpp
    SimpleGame/PerformanceProfiler.cpp
    SimpleGame/Actor.cpp
    SimpleGame/FirstLevel.cpp
    SimpleGame/SaveGame.cpp
    SimpleGame/SaveSlots.cpp
    SimpleGame/OpeningVideo.cpp
    SimpleGame/FirstLevelCutscene.cpp
    SimpleGame/FirstLevelDialogue.cpp
    SimpleGame/FirstLevelHud.cpp
    SimpleGame/FirstLevelMenu.cpp
    SimpleGame/FirstLevelSave.cpp
    SimpleGame/FirstLevelHitFx.cpp
    SimpleGame/FirstLevelEconomy.cpp
    SimpleGame/FirstLevelBoss.cpp
    SimpleGame/FirstLevelRaid.cpp
    SimpleGame/FirstLevelShop.cpp
    SimpleGame/FirstLevelTravel.cpp
    SimpleGame/FirstLevelDamage.cpp
    SimpleGame/FirstLevelWorld.cpp
    SimpleGame/FirstLevelVillages.cpp
    SimpleGame/FirstLevelUI.cpp
    SimpleGame/FirstLevelInventory.cpp
    SimpleGame/WorldMonitor.cpp
    SimpleGame/LevelMap.cpp
    SimpleGame/ModelCache.cpp
    SimpleGame/SimpleGame.cpp
    SimpleGame/TutorialRenderer.cpp
    SimpleGame/SkinnedAsset.cpp
    SimpleGame/SkinnedRenderer.cpp
    SimpleGame/WorldPlayer.cpp
    SimpleGame/WorldSet.cpp
    SimpleGame/WorldSetAnimation.cpp
    SimpleGame/WorldSetVillageProps.cpp
    SimpleGame/WorldSetFieldProps.cpp
    SimpleGame/TutorialRendererImages.cpp
    SimpleGame/TutorialRendererText.cpp
    SimpleGame/GameFont.cpp
    SimpleGame/GameAudio.cpp
    SimpleGame/GameAudioBackend.c
    SimpleGame/FirstLevelWorldSet.cpp
    SimpleGame/Test3DScene.cpp
    SimpleGame/SkinnedTextures.cpp
    SimpleGame/TutorialGame.cpp
    SimpleGame/stdafx.cpp
)
target_compile_definitions(SimpleGame PRIVATE GLFW_INCLUDE_NONE UNICODE _UNICODE _CONSOLE)
target_compile_options(SimpleGame PRIVATE /utf-8 /W3)
target_link_libraries(SimpleGame PRIVATE glfw game_glew opengl32 gdi32 user32 shell32 ole32 uuid windowscodecs psapi)
set_target_properties(SimpleGame PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:SimpleGame>")
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT SimpleGame)

find_program(POWERSHELL_EXECUTABLE NAMES powershell pwsh REQUIRED)
# Always run asset deployment, even if only GLB/PNG/font files changed.
# CMP0112 is NEW via cmake_minimum_required: TARGET_FILE_DIR creates no reverse dependency.
add_custom_target(copy_runtime_assets
    COMMAND "${POWERSHELL_EXECUTABLE}" -NoProfile -ExecutionPolicy Bypass
            -File "${CMAKE_SOURCE_DIR}/SimpleGame/CopyRuntimeAssets.ps1"
            -Repository "${CMAKE_SOURCE_DIR}"
            -OutputDirectory "$<TARGET_FILE_DIR:SimpleGame>"
    VERBATIM)
add_dependencies(SimpleGame copy_runtime_assets)
add_custom_target(verify_assets
    COMMAND "${POWERSHELL_EXECUTABLE}" -NoProfile -ExecutionPolicy Bypass
            -File "${CMAKE_SOURCE_DIR}/SimpleGame/CopyRuntimeAssets.ps1"
            -Repository "${CMAKE_SOURCE_DIR}"
            -OutputDirectory "${CMAKE_BINARY_DIR}/asset-validation" -ValidateOnly
    VERBATIM)

option(GAMESOGONG_BUILD_INPUT_TESTS "Build headless GLFW key-translation checks" OFF)
if(GAMESOGONG_BUILD_INPUT_TESTS)
    enable_testing()
    add_executable(WindowInputChecks tests/window_input_checks.cpp)
    target_include_directories(WindowInputChecks PRIVATE SimpleGame)
    add_test(NAME window_input_mapping COMMAND WindowInputChecks)
endif()
