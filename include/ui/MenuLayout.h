#pragma once
// MenuLayout.h - positions of every clickable element. Shared by the input code
// (hit testing) and the renderer (drawing), so they can never disagree.

#include <vector>

#include "core/GameState.h"
#include "math/Vec2.h"

namespace raster {
namespace ui {

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    bool contains(const Vec2& p) const {
        return p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h;
    }
};

enum class ButtonAction {
    Start, HowToPlay, Exit, Resume, Restart, MainMenu,
    PlayCampaign, PlayEndless, PlayBossRush, PlayHardcore,  // mode select
    Offer1, Offer2, Offer3, Offer4, Reroll, NextWave        // shop
};

struct Button {
    Rect rect;
    const char* label;
    ButtonAction action;
};

// Buttons 0-3 of ModeSelect are the mode cards, of Shop the offer cards.
// Buttons shown in a state (empty while playing).
std::vector<Button> buttonsFor(GameState state);

// The three weapon cards of the gameplay HUD (index 0..2).
Rect weaponCard(int index);

}  // namespace ui
}  // namespace raster
