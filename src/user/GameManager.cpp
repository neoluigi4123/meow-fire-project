#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "GameManagerData.h"
#include "levelHandlerData.h"
#include "EndScreenData.h"
#include "Fade.h"
#include "CharacterData.h"
#include "bitmapTextData.h"
#include <cmath>
#include <cstdio>

namespace P64::Script::CD8F6CFD8E3D0DFE
{
  P64_DATA_TYPE(User::GameManagerData);

  void init(Object& obj, Data *data)
  {
    User::gHasPlayedGameThisSession = true;
    User::resetRunEndState();
    User::resetScore();
    if (data->maxTime <= 0.0f) data->maxTime = 180.0f;
    data->elapsedTime = 0.0f;
    data->currentScore = 0;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (User::gRunEndState.transitionTriggered) return;

    data->elapsedTime += deltaTime;
    float remainingTime = data->maxTime - data->elapsedTime;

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
    else if (User::isFloorBossDefeated(User::MAX_FLOORS - 1))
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
    float remainingTime = data->maxTime - data->elapsedTime;
    if (remainingTime < 0.0f) remainingTime = 0.0f;

    int totalSeconds = static_cast<int>(std::ceil(remainingTime));
    char timerText[24];
    std::snprintf(timerText, sizeof(timerText), "TIME %02d:%02d",
      totalSeconds / 60, totalSeconds % 60);

    if (!BitmapText::begin()) return;

    BitmapText::drawLine(
      timerText,
      8.0f,
      8.0f,
      1.5f,
      RGBA32(255, 255, 255, 255),
      BitmapText::Align::Right,
      (float)display_get_width() - 16.0f
    );
    BitmapText::end();
  }
}