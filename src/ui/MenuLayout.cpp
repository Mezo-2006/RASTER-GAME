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

// Four tall cards side by side.
Rect card(int index) {
    constexpr float kWidth = 260.0f;
    constexpr float kGap = 24.0f;
    const float left = (config::kWorldWidth - 4.0f * kWidth - 3.0f * kGap) * 0.5f;
    return {left + static_cast<float>(index) * (kWidth + kGap), 226.0f, kWidth, 340.0f};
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
        case GameState::ModeSelect:
            return {{card(0), "CAMPAIGN", ButtonAction::PlayCampaign},
                    {card(1), "ENDLESS", ButtonAction::PlayEndless},
                    {card(2), "BOSS RUSH", ButtonAction::PlayBossRush},
                    {card(3), "HARDCORE", ButtonAction::PlayHardcore},
                    centred(84.0f, "BACK", ButtonAction::MainMenu)};
        case GameState::Shop:
            return {{card(0), "", ButtonAction::Offer1},
                    {card(1), "", ButtonAction::Offer2},
                    {card(2), "", ButtonAction::Offer3},
                    {card(3), "", ButtonAction::Offer4},
                    {{300.0f, 138.0f, 320.0f, 52.0f}, "REROLL", ButtonAction::Reroll},
                    {{660.0f, 138.0f, 320.0f, 52.0f}, "NEXT WAVE", ButtonAction::NextWave}};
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
        case GameState::CoinDrop:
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
