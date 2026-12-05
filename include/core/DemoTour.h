#pragma once
// DemoTour.h - `RASTER.exe --tour <folder>` drives the real game through every
// screen and saves a screenshot of each. Used for the report and visual checks.
//
// Input goes through the same Game functions that the mouse and keyboard use.
// To reach late screens quickly the tour also jumps between waves.

#include <functional>
#include <string>
#include <vector>

#include "core/Game.h"

namespace raster {

class DemoTour {
public:
    DemoTour();

    bool finished() const { return next_ >= steps_.size(); }
    // Advances one frame; returns a screenshot name when this frame should be saved.
    std::string advance(Game& game);

private:
    struct Step {
        int frames;                        // frames to simulate after the action
        std::function<void(Game&)> action;  // runs once, before those frames
        std::string shot;                  // saved on the last of those frames
    };
    void add(int frames, std::function<void(Game&)> action, std::string shot = "");

    std::vector<Step> steps_;
    size_t next_ = 0;
    int frame_ = 0;
};

}  // namespace raster
