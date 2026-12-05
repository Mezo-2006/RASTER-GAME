# RASTER: Draw to Survive - Phase 1 prototype

C++17, OpenGL (compatibility pipeline), FreeGLUT, CMake.

Build and test on Windows with MSYS2 UCRT64:

    pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-freeglut mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
    .\build.ps1 -Run

Controls: A/D or arrows move, mouse aims, drag draws a Bresenham laser (demo),
P pauses, R restarts, ESC exits.
