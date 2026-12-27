#pragma once
#include "script/userScript.h"

namespace P64::User
{
  inline bool gHasPlayedGameThisSession = false;

  // score init
  inline uint32_t gRunScore = 0;

  inline void addScore(uint32_t points)
  {
    gRunScore += points;
  }

  inline void resetScore()
  {
    gRunScore = 0;
  }

  struct GameManagerData
  {
    [[P64::Name("Max Time (s)")]]
    float maxTime = 300.0f;

    float elapsedTime = 0.0f;
    int32_t currentScore = 0;
    bool timerPausedForFloorChange = false;
    uint8_t timerPausedFloor = 0;
  };
}
