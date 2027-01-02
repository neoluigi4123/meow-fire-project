#pragma once
#include "audio/audioManager.h"
#include <cstdlib>

namespace P64::User
{
  inline float randomFloat(float min, float max)
  {
    const float unit = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
    return min + unit * (max - min);
  }

  inline Audio::Handle playSfx(uint32_t assetId, float volume = 1.0f, float pitch = 1.0f)
  {
    Audio::Handle handle = AudioManager::play2D(assetId);
    handle.setVolume(volume);
    handle.setSpeed(pitch);
    return handle;
  }
}
