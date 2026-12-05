// main.cpp - FreeGLUT application lifecycle: window, callbacks, timer loop.
//
// GLUT callbacks cannot carry user data, so the single application object is
// reached through app(), a function-local static (no mutable globals).

#include <GL/freeglut.h>

#ifdef _WIN32
#include <mmsystem.h>
#endif

#include <algorithm>
#include <string>

#include "core/Config.h"
#include "core/Game.h"
#include "graphics/Renderer.h"
#include "math/Viewport.h"
#include "ui/UIManager.h"

namespace {

using namespace raster;

struct App {
    Game game;
    Viewport viewport;
    int windowWidth = config::kWindowWidth;
    int windowHeight = config::kWindowHeight;
    int lastTicks = 0;
    double nextFrame = 0.0;  // ideal time of the next tick, in milliseconds
    std::string screenshotPath;  // --screenshot <file.bmp>: save one frame and exit
    int frames = 0;
};

App& app() {
    static App instance;
    return instance;
}

// Maps a mouse position to world space; returns false in the letterbox bars.
bool toWorld(int x, int y, Vec2& world) {
    return screenToWorld(app().viewport, app().windowHeight, x, y, config::kWorldWidth,
                         config::kWorldHeight, world);
}

void reshape(int width, int height) {
    app().windowWidth = width;
    app().windowHeight = std::max(height, 1);
    app().viewport = computeViewport(width, height, config::kWorldWidth, config::kWorldHeight);
    gfx::applyProjection(app().viewport, width, height);
}

void display() {
    ui::render(app().game);
    if (!app().screenshotPath.empty() && ++app().frames == 150) {
        gfx::saveScreenshot(app().screenshotPath, app().windowWidth, app().windowHeight);
        glutLeaveMainLoop();
    }
    glutSwapBuffers();  // double buffering
}

// Timer-driven loop (no busy waiting). Delta time keeps speeds frame independent.
void tick(int) {
    const int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = static_cast<float>(now - app().lastTicks) / 1000.0f;
    app().lastTicks = now;
    dt = std::min(dt, config::kMaxDeltaTime);  // no huge jumps after a stall

    app().game.update(dt);
    if (app().game.quitRequested()) {
        glutLeaveMainLoop();
        return;
    }
    glutPostRedisplay();

    // Schedule against an ideal timeline so rounding does not lower the frame rate.
    app().nextFrame += config::kTargetFrameMs;
    if (app().nextFrame < now) app().nextFrame = now;
    glutTimerFunc(static_cast<unsigned int>(std::max(0.0, app().nextFrame - now)), tick, 0);
}

void keyboard(unsigned char key, int, int) { app().game.keyDown(key); }
void keyboardUp(unsigned char key, int, int) { app().game.keyUp(key); }

void specialInput(int key, bool down) {
    if (key == GLUT_KEY_LEFT) app().game.arrowKey(true, down);
    if (key == GLUT_KEY_RIGHT) app().game.arrowKey(false, down);
    if (key == GLUT_KEY_F11 && down) glutFullScreenToggle();
}
void special(int key, int, int) { specialInput(key, true); }
void specialUp(int key, int, int) { specialInput(key, false); }

void mouse(int button, int state, int x, int y) {
    if (button != GLUT_LEFT_BUTTON && button != GLUT_RIGHT_BUTTON) return;
    const MouseButton which = button == GLUT_LEFT_BUTTON ? MouseButton::Left : MouseButton::Right;
    Vec2 world;
    const bool inside = toWorld(x, y, world);
    if (state == GLUT_DOWN) {
        app().game.mouseDown(which, world, inside);
    } else {
        app().game.mouseUp(which, world);
    }
}

void motion(int x, int y) {
    Vec2 world;
    toWorld(x, y, world);
    app().game.mouseMove(world);
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetProcessDPIAware();  // crisp pixels on scaled displays
    timeBeginPeriod(1);    // 1 ms timer resolution for a steady 60 FPS
#endif
    glutInit(&argc, argv);
    if (argc > 2 && std::string(argv[1]) == "--screenshot") app().screenshotPath = argv[2];
    // The default FreeGLUT context is a compatibility context, which provides
    // glBegin/glEnd and the matrix stack required by the coursework.
    glutSetOption(GLUT_MULTISAMPLE, 8);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_MULTISAMPLE);
    if (!glutGet(GLUT_DISPLAY_MODE_POSSIBLE)) glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(config::kWindowWidth, config::kWindowHeight);
    glutInitWindowPosition(
        std::max(0, (glutGet(GLUT_SCREEN_WIDTH) - config::kWindowWidth) / 2),
        std::max(0, (glutGet(GLUT_SCREEN_HEIGHT) - config::kWindowHeight) / 2));
    glutCreateWindow("RASTER: Draw to Survive");
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutKeyboardUpFunc(keyboardUp);
    glutSpecialFunc(special);
    glutSpecialUpFunc(specialUp);
    glutMouseFunc(mouse);
    glutMotionFunc(motion);
    glutPassiveMotionFunc(motion);
    glutIgnoreKeyRepeat(1);

    app().lastTicks = glutGet(GLUT_ELAPSED_TIME);
    app().nextFrame = app().lastTicks;
    glutTimerFunc(0, tick, 0);
    glutMainLoop();

#ifdef _WIN32
    timeEndPeriod(1);
#endif
    return 0;
}
