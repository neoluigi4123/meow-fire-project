#include "script/userScript.h"
#include "renderer/drawLayer.h"
#include "scene/sceneManager.h"
#include "GameManagerData.h"
#include "levelHandlerData.h"
#include "EndScreenData.h"
#include "Fade.h"
#include "CharacterData.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace P64::Script::CD8F6CFD8E3D0DFE
{
  P64_DATA_TYPE(User::GameManagerData);

  sprite_t* g_clockSpr = nullptr;
  int g_clockSpriteIdx = -1;

  int getClockSpriteIndex(float remainingTime)
  {
    float x = std::max(0.0f, remainingTime);
    int idx = static_cast<int>(7.8f * std::logf(1.0f + x / 6.0f));
    return std::clamp(idx, 0, 35);
  }

  void updateClockSprite(float remainingTime)
  {
    int targetIdx = getClockSpriteIndex(remainingTime);
    if (targetIdx == g_clockSpriteIdx && g_clockSpr != nullptr) return;

    if (g_clockSpr)
    {
      rspq_wait();
      sprite_free(g_clockSpr);
      g_clockSpr = nullptr;
    }

    char path[64];
    std::snprintf(path, sizeof(path), "rom:/Textures/HUD/ClockRenders/%04d.sprite", targetIdx);
    g_clockSpr = sprite_load(path);
    g_clockSpriteIdx = targetIdx;
  }

  void init(Object& obj, Data *data)
  {
    User::gHasPlayedGameThisSession = true;
    User::resetRunEndState();
    User::resetScore();
    if (data->maxTime <= 0.0f) data->maxTime = 300.0f;
    data->maxTime = std::min(data->maxTime, 600.0f);
    data->elapsedTime = 0.0f;
    data->currentScore = 0;
    data->timerPausedForFloorChange = false;
    data->timerPausedFloor = User::gCurrentFloor;

    g_clockSpriteIdx = -1;
    updateClockSprite(data->maxTime);
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (User::gRunEndState.transitionTriggered) return;

    if (data->timerPausedForFloorChange)
    {
      if (User::gCurrentFloor != data->timerPausedFloor)
        data->timerPausedForFloorChange = false;
    }

    const uint8_t finalBossFloor = User::gFloorCount - 1;

    // no timer bonus for the final boss
    if (!data->timerPausedForFloorChange &&
        User::gCurrentFloor != finalBossFloor &&
        User::isFloorBossDefeated(User::gCurrentFloor) &&
        !User::gFloorBossTimerBonusAwarded[User::gCurrentFloor])
    {
      data->maxTime = std::min(data->maxTime + 180.0f, 600.0f);
      User::gFloorBossTimerBonusAwarded[User::gCurrentFloor] = true;
      data->timerPausedForFloorChange = true;
      data->timerPausedFloor = User::gCurrentFloor;
    }

    if (!data->timerPausedForFloorChange)
      data->elapsedTime += deltaTime;
    float remainingTime = data->maxTime - data->elapsedTime;
    updateClockSprite(remainingTime);

    if (remainingTime <= 0.0f)
    {
      User::triggerRunEnd(User::EndReason::NO_MORE_TIME, User::gRunScore, data->elapsedTime);
      User::Fade::toScene(4, 0.5f, 0.5f);
      return;
    }
    if (gPlayerObj)
    {
      if (auto* playerData = gPlayerObj->getScriptData<User::CharacterData>())
      {
        if (playerData->life <= 0)
        {
          User::triggerRunEnd(User::EndReason::NO_MORE_HEALTH, User::gRunScore, data->elapsedTime);
          User::Fade::toScene(4, 0.5f, 0.5f);
          return;
        }
      }
    }

    if (User::isFloorBossDefeated(finalBossFloor))
    {
      User::addScore(150);
      if (remainingTime > 0.0f)
      {
        User::addScore((uint32_t)(remainingTime * 10.0f)); // add 10 pts per remaining seconds 
      }
      User::triggerRunEnd(User::EndReason::VICTORY, User::gRunScore, data->elapsedTime);
      User::Fade::toScene(4, 1.5f, 0.8f, {255, 255, 255, 255});
      return;
    }
  }

  void draw(Object& obj, Data *data, float deltaTime)
  {
    if (!g_clockSpr) return;

    float x = 320 - 66.0f;
    float y = 8.0f;
    float scale = 1.0f;

    P64::DrawLayer::use2D();
    rdpq_set_mode_standard();
    rdpq_mode_filter(FILTER_POINT);
    rdpq_mode_combiner(RDPQ_COMBINER_TEX);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);

    rdpq_blitparms_t parms{};
    parms.scale_x = scale;
    parms.scale_y = scale;
    rdpq_sprite_blit(g_clockSpr, x, y, &parms);

    P64::DrawLayer::useDefault();
  }

  void destroy(Object& obj, Data *data)
  {
    if (g_clockSpr)
    {
      rspq_wait();
      sprite_free(g_clockSpr);
      g_clockSpr = nullptr;
    }
    g_clockSpriteIdx = -1;
  }
}