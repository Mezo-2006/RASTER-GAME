cmake_minimum_required(VERSION 3.16)
project(RASTER VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(RASTER_BUILD_TESTS "Build the automated tests" ON)
option(RASTER_STATIC "Link FreeGLUT and the C++ runtime statically (no DLLs to ship)" ON)

if(MSVC)
    add_compile_options(/W4)
    add_compile_definitions(NOMINMAX _CRT_SECURE_NO_WARNINGS)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wshadow)
endif()

# ---- Game logic: no OpenGL, so it can be tested without a window -------------
add_library(raster_core STATIC
    src/math/Viewport.cpp
    src/graphics/RasterAlgorithms.cpp
    src/entities/Player.cpp
    src/graphics/ParticleSystem.cpp
    src/entities/Enemy.cpp
    src/weapons/Laser.cpp
    src/weapons/Shield.cpp
    src/weapons/BezierMissile.cpp
    src/systems/CollisionSystem.cpp
    src/systems/CombatSystem.cpp
    src/systems/BossController.cpp
    src/systems/WaveManager.cpp
    src/systems/Upgrades.cpp
    src/systems/CoinBoard.cpp
    src/ui/MenuLayout.cpp
    src/core/World.cpp
    src/core/Game.cpp
    src/core/DemoTour.cpp
)
target_include_directories(raster_core PUBLIC ${CMAKE_SOURCE_DIR}/include)

# ---- Rendering executable ----------------------------------------------------
set(OpenGL_GL_PREFERENCE LEGACY)
find_package(OpenGL REQUIRED)
find_package(FreeGLUT CONFIG QUIET)   # MSYS2, vcpkg
if(NOT FreeGLUT_FOUND)
    find_package(GLUT REQUIRED)       # other installations
endif()

add_executable(RASTER
    src/main.cpp
    src/graphics/Renderer.cpp
    src/graphics/SceneRenderer.cpp
    src/graphics/EffectsRenderer.cpp
    src/graphics/XRayOverlay.cpp
    src/ui/Hud.cpp
    src/ui/Screens.cpp
    src/ui/BonusScreens.cpp
    src/audio/Audio.cpp
    src/ui/UIManager.cpp
)
target_link_libraries(RASTER PRIVATE raster_core)

if(RASTER_STATIC AND TARGET FreeGLUT::freeglut_static)
    target_link_libraries(RASTER PRIVATE FreeGLUT::freeglut_static)
elseif(TARGET FreeGLUT::freeglut)
    target_link_libraries(RASTER PRIVATE FreeGLUT::freeglut)
else()
    target_link_libraries(RASTER PRIVATE GLUT::GLUT)
endif()
if(TARGET OpenGL::GLU)
    target_link_libraries(RASTER PRIVATE OpenGL::GLU)
endif()
target_link_libraries(RASTER PRIVATE OpenGL::GL)

if(WIN32)
    target_link_libraries(RASTER PRIVATE winmm gdi32)
    enable_language(RC)
    target_sources(RASTER PRIVATE resources/raster.rc)  # application icon
    set_target_properties(RASTER PROPERTIES WIN32_EXECUTABLE ON)  # no console window
    if(MSVC)
        target_link_options(RASTER PRIVATE /ENTRY:mainCRTStartup)
    endif()
endif()
if(MINGW AND RASTER_STATIC)
    target_link_options(RASTER PRIVATE -static)
endif()

# ---- Tests -------------------------------------------------------------------
if(RASTER_BUILD_TESTS)
    enable_testing()
    foreach(suite RasterTests CollisionTests GameplayTests)
        add_executable(${suite} tests/${suite}.cpp)
        target_link_libraries(${suite} PRIVATE raster_core)
        if(MINGW AND RASTER_STATIC)
            target_link_options(${suite} PRIVATE -static)
        endif()
        add_test(NAME ${suite} COMMAND ${suite})
    endforeach()
endif()
