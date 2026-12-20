// main.cpp - FreeGLUT application lifecycle: window, callbacks, timer loop.
//
// GLUT callbacks cannot carry user data, so the single application object is
// reached through app(), a function-local static (no mutable globals).

#include <GL/freeglut.h>

#ifdef _WIN32
#include <mmsystem.h>
#endif

#include <algorithm>
#include <fstream>
#include <memory>
#include <random>
#include <string>

#include "audio/Audio.h"
#include "core/Config.h"
#include "core/DemoTour.h"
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
    bool windowClosed = false;  // set by the close button
    int screenshotCount = 0;
    bool screenshotRequested = false;

    // Scripted screenshot tour (--tour <folder>).
    std::unique_ptr<DemoTour> tour;
    std::string tourFolder;
    std::string pendingShot;

    // Frame-rate measurement (--fps-log <file>), written when the game closes.
    std::string fpsLogPath;
    long framesDrawn = 0;
    int firstFrameTicks = 0;
    int lastFrameTicks = 0;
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
    app().windowWidth = std::max(width, 1);
    app().windowHeight = std::max(height, 1);
    app().viewport = computeViewport(width, height, config::kWorldWidth, config::kWorldHeight);
    gfx::applyProjection(app().viewport);
}

void display() {
    App& a = app();
    ui::render(a.game);
    a.lastFrameTicks = glutGet(GLUT_ELAPSED_TIME);
    if (a.framesDrawn++ == 0) a.firstFrameTicks = a.lastFrameTicks;
    // Read the back buffer before swapping.
    if (!a.pendingShot.empty()) {
        gfx::saveScreenshot(a.tourFolder + "/" + a.pendingShot + ".bmp", a.windowWidth, a.windowHeight);
        a.pendingShot.clear();
    }
    if (a.screenshotRequested) {
        a.screenshotRequested = false;
        gfx::saveScreenshot("screenshot_" + std::to_string(++a.screenshotCount) + ".bmp",
                            a.windowWidth, a.windowHeight);
    }
    glutSwapBuffers();  // double buffering
}

// Timer-driven loop (no busy waiting). Delta time keeps speeds frame independent.
void tick(int) {
    App& a = app();
    // After the close button there is no window: stop scheduling GLUT calls.
    if (a.windowClosed) return;
    const int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = static_cast<float>(now - a.lastTicks) / 1000.0f;
    a.lastTicks = now;
    dt = std::min(dt, config::kMaxDeltaTime);  // no huge jumps after a stall or pause

    if (a.tour) {  // fixed time step; several simulated frames per drawn frame
        std::string shot;
        for (int i = 0; i < 8 && shot.empty() && !a.tour->finished(); ++i) {
            shot = a.tour->advance(a.game);
            a.game.update(config::kTargetFrameMs / 1000.0f);
        }
        a.pendingShot = shot;
        if (a.tour->finished() && shot.empty()) {
            glutLeaveMainLoop();
            return;
        }
        glutPostRedisplay();
        glutTimerFunc(10, tick, 0);
        return;
    }

    a.game.update(dt);
    for (const Sound sound : a.game.takeSounds()) audio::play(sound);
    audio::setMusic(a.game.music());
    audio::setMuted(a.game.muted());
    if (a.game.quitRequested()) {
        glutLeaveMainLoop();
        return;
    }
    glutPostRedisplay();

    // Schedule against an ideal timeline so rounding does not lower the frame rate.
    a.nextFrame += config::kTargetFrameMs;
    if (a.nextFrame < now) a.nextFrame = now;
    glutTimerFunc(static_cast<unsigned int>(std::max(0.0, a.nextFrame - now)), tick, 0);
}

// ---- Input (ignored while the scripted tour is running) ---------------------

void keyboard(unsigned char key, int, int) {
    if (!app().tour) app().game.keyDown(key);
}
void keyboardUp(unsigned char key, int, int) {
    if (!app().tour) app().game.keyUp(key);
}

void specialInput(int key, bool down) {
    if (key == GLUT_KEY_F11 && down) glutFullScreenToggle();
    if (key == GLUT_KEY_F12 && down) app().screenshotRequested = true;
    if (app().tour) return;
    if (key == GLUT_KEY_LEFT) app().game.arrow(ArrowKey::Left, down);
    if (key == GLUT_KEY_RIGHT) app().game.arrow(ArrowKey::Right, down);
    if (key == GLUT_KEY_UP) app().game.arrow(ArrowKey::Up, down);
    if (key == GLUT_KEY_DOWN) app().game.arrow(ArrowKey::Down, down);
}
void special(int key, int, int) { specialInput(key, true); }
void specialUp(int key, int, int) { specialInput(key, false); }

void mouse(int button, int state, int x, int y) {
    if (app().tour) return;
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
    if (app().tour) return;
    Vec2 world;
    toWorld(x, y, world);
    app().game.mouseMove(world);
}

void windowStatus(int status) {
    if (!app().tour && status == GLUT_HIDDEN) app().game.pauseIfRunning();
}

void closed() { app().windowClosed = true; }

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetProcessDPIAware();  // crisp pixels on scaled displays
    timeBeginPeriod(1);    // 1 ms timer resolution for a steady 60 FPS
#endif
    glutInit(&argc, argv);
    if (argc > 2 && std::string(argv[1]) == "--tour") {
        app().tour = std::make_unique<DemoTour>();
        app().tourFolder = argv[2];
    } else if (argc > 2 && std::string(argv[1]) == "--fps-log") {
        app().fpsLogPath = argv[2];
    }

    // The default FreeGLUT context is a compatibility context, which provides
    // glBegin/glEnd and the matrix stack required by the coursework.
    glutSetOption(GLUT_MULTISAMPLE, 8);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_MULTISAMPLE);
    if (!glutGet(GLUT_DISPLAY_MODE_POSSIBLE)) glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    // Start with the largest 16:9 window that comfortably fits the screen. The
    // screenshot tour always uses the logical 1280 x 720.
    const int screenWidth = glutGet(GLUT_SCREEN_WIDTH);
    const int screenHeight = glutGet(GLUT_SCREEN_HEIGHT);
    float scale = 1.0f;
    if (!app().tour && screenWidth > 0 && screenHeight > 0) {
        scale = std::min(0.90f * static_cast<float>(screenWidth) / config::kWorldWidth,
                         0.84f * static_cast<float>(screenHeight) / config::kWorldHeight);
        scale = std::max(0.5f, std::min(scale, 2.0f));
    }
    const int width = static_cast<int>(config::kWorldWidth * scale);
    const int height = static_cast<int>(config::kWorldHeight * scale);
    glutInitWindowSize(width, height);
    glutInitWindowPosition(std::max(0, (screenWidth - width) / 2),
                           std::max(0, (screenHeight - height) / 2));
    glutCreateWindow("RASTER: Draw to Survive");
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutSetCursor(GLUT_CURSOR_CROSSHAIR);

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutKeyboardUpFunc(keyboardUp);
    glutSpecialFunc(special);
    glutSpecialUpFunc(specialUp);
    glutMouseFunc(mouse);
    glutMotionFunc(motion);
    glutPassiveMotionFunc(motion);
    glutWindowStatusFunc(windowStatus);
    glutCloseFunc(closed);
    glutIgnoreKeyRepeat(1);

    if (!app().tour) {  // the tour stays silent and repeatable
        app().game.seed(std::random_device{}());
        audio::start();
    }
    app().lastTicks = glutGet(GLUT_ELAPSED_TIME);
    app().nextFrame = app().lastTicks;
    glutTimerFunc(0, tick, 0);
    glutMainLoop();
    audio::stop();

    const App& a = app();
    if (!a.fpsLogPath.empty() && a.lastFrameTicks > a.firstFrameTicks) {
        const double seconds = (a.lastFrameTicks - a.firstFrameTicks) / 1000.0;
        std::ofstream(a.fpsLogPath) << "frames=" << a.framesDrawn << " seconds=" << seconds
                                    << " fps=" << (a.framesDrawn - 1) / seconds << std::endl;
    }

#ifdef _WIN32
    timeEndPeriod(1);
#endif
    return 0;
}
