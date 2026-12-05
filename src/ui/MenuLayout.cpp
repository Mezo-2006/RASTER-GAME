#include "ui/MenuLayout.h"

#include "core/Config.h"

namespace raster {
namespace ui {

namespace {
Button centred(float y, const char* label, ButtonAction action) {
    constexpr float kWidth = 320.0f;
    constexpr float kHeight = 52.0f;
    return {{(config::kWorldWidth - kWidth) * 0.5f, y, kWidth, kHeight}, label, action};
}
}  // namespace

std::vector<Button> buttonsFor(GameState state) {
    switch (state) {
        case GameState::MainMenu:
            return {centred(300.0f, "START GAME", ButtonAction::Start),
                    centred(234.0f, "HOW TO PLAY", ButtonAction::HowToPlay),
                    centred(168.0f, "EXIT", ButtonAction::Exit)};
        case GameState::HowToPlay:
            return {centred(34.0f, "BACK", ButtonAction::MainMenu)};
        case GameState::Paused:
            return {centred(360.0f, "RESUME", ButtonAction::Resume),
                    centred(294.0f, "RESTART", ButtonAction::Restart),
                    centred(228.0f, "RETURN TO MENU", ButtonAction::MainMenu)};
        case GameState::GameOver:
            return {centred(150.0f, "RESTART", ButtonAction::Restart),
                    centred(84.0f, "RETURN TO MENU", ButtonAction::MainMenu)};
        case GameState::Victory:
            return {centred(150.0f, "PLAY AGAIN", ButtonAction::Restart),
                    centred(84.0f, "RETURN TO MENU", ButtonAction::MainMenu)};
        case GameState::Playing:
        case GameState::WaveComplete:
            break;
    }
    return {};
}

Rect weaponCard(int index) {
    constexpr float kWidth = 146.0f;
    constexpr float kGap = 8.0f;
    constexpr float kRight = config::kWorldWidth - 16.0f;
    return {kRight - (3.0f - static_cast<float>(index)) * kWidth -
                (2.0f - static_cast<float>(index)) * kGap,
            16.0f, kWidth, 86.0f};
}

}  // namespace ui
}  // namespace raster
