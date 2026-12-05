#pragma once
// Game.h - lifecycle, state machine and input handling. Contains no OpenGL.

#include <vector>

#include "core/GameState.h"
#include "core/InputManager.h"
#include "core/World.h"
#include "ui/MenuLayout.h"
#include "weapons/DrawingTool.h"

namespace raster {

enum class MouseButton { Left, Right };
enum class ArrowKey { Left, Right, Up, Down };

class Game {
public:
    Game() = default;

    void update(float dt);

    // ---- Input, already translated into world coordinates --------------------
    void keyDown(unsigned char key);
    void keyUp(unsigned char key);
    void arrow(ArrowKey key, bool down);
    void mouseMove(const Vec2& world);
    void mouseDown(MouseButton button, const Vec2& world, bool insideViewport);
    void mouseUp(MouseButton button, const Vec2& world);

    // ---- Commands ------------------------------------------------------------
    void startRun();  // new run, straight into Playing
    void showMainMenu();
    void togglePause();
    void pauseIfRunning();  // used when the window is minimised or hidden
    void activate(ui::ButtonAction action);

    // ---- Queries (renderer and tests) ----------------------------------------
    GameState state() const { return state_; }
    // While paused: the state that will be resumed (used to draw the HUD behind).
    GameState resumeState() const { return resumeState_; }
    const World& world() const { return world_; }
    World& world() { return world_; }  // for tests and the screenshot script
    const DrawingTool& tool() const { return tool_; }
    Vec2 mouse() const { return input_.mouse; }
    bool xray() const { return xray_; }
    bool quitRequested() const { return quit_; }
    float uiTime() const { return uiTime_; }        // never stops, drives menu animation
    float sceneTime() const { return sceneTime_; }  // background clock, frozen in pause
    float stateTime() const { return stateTime_; }  // seconds in the current state
    float transition() const { return transition_; }  // 1 -> 0 fade after a state change
    float intermissionLeft() const { return intermission_; }
    int selectedButton() const { return selected_; }
    int lastWaveBonus() const { return lastWaveBonus_; }
    int coreBonus() const { return coreBonus_; }

private:
    void enter(GameState next);
    void simulate(float dt);
    bool inMenu() const;
    void pressInArena(const Vec2& at);

    GameState state_ = GameState::MainMenu;
    GameState resumeState_ = GameState::Playing;
    World world_;
    InputManager input_;
    DrawingTool tool_;
    bool xray_ = false;
    bool quit_ = false;
    float uiTime_ = 0.0f;
    float stateTime_ = 0.0f;
    float sceneTime_ = 0.0f;
    float transition_ = 1.0f;
    float intermission_ = 0.0f;
    float endDelay_ = 0.0f;  // lets the final explosion play before the end screen
    int selected_ = 0;
    int lastWaveBonus_ = 0;
    int coreBonus_ = 0;
};

}  // namespace raster
