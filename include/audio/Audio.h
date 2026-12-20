#pragma once
// Audio.h - procedural sound: every effect and all music is synthesised in C++.
// No audio files and no library beyond winmm, which is part of Windows.

#include "audio/SoundEvents.h"

namespace raster {
namespace audio {

// Opens the sound device and starts the mixer. Returns false (and every other call
// becomes a harmless no-op) when there is no sound device.
bool start();
void stop();

void play(Sound sound);
void setMusic(Music music);  // cross-fades; calling it with the current track does nothing
void setMuted(bool muted);

}  // namespace audio
}  // namespace raster
