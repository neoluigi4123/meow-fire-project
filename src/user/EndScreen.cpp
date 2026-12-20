#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "renderer/drawLayer.h"
#include "EndScreenData.h"
#include "levelHandlerData.h"
#include "bitmapTextData.h"
#include "fade.h"
#include <cstdio>

namespace P64::Script::C7F5A2FECDC86729
{
  constexpr uint16_t SCENE_GAME = 1;
  constexpr uint16_t SCENE_TITLE = 2;

  enum BTNType : uint8_t
  {
    BTN_RETRY = 0,
    BTN_TITLE = 1,
    BTN_COUNT
  };

  P64_DATA(
    float stickMax = 80.0f;
    int8_t selectionID = 0;
    bool stickNeutral = true;
    float inputLockTimer = 0.5f;
  );

  // static rdpq_font_t *sFont = nullptr;
  static const char *sTitle = "";
  static const char *sReason = "";
  static char sScoreText[24] = {};
  static char sTimeText[32] = {};
  static color_t sBannerColor = {60, 60, 80, 255};
  static color_t sReasonColor = {220, 220, 220, 255};

  void init(Object& obj, Data *data)
  {
    if (data->stickMax <= 0.0f) data->stickMax = 80.0f;
    data->selectionID = BTN_RETRY;
    data->stickNeutral = true;
    data->inputLockTimer = 0.5f; // prevents accidental confirm when dying

    const auto &state = User::gRunEndState;

    if (state.reason == User::EndReason::VICTORY)
    {
      sTitle = "VICTORY";
      sReason = "You overcame the flames !";
      sBannerColor = {50, 150, 75, 255};
      sReasonColor = {195, 255, 205, 255};
    }
    else if (state.reason == User::EndReason::NO_MORE_TIME)
    {
      sTitle = "GAME OVER";
      sReason = "Tick Tock... Time's up...";
      sBannerColor = {160, 50, 50, 255};
      sReasonColor = {255, 195, 195, 255};
    }
    else if (state.reason == User::EndReason::NO_MORE_HEALTH)
    {
      sTitle = "GAME OVER";
      sReason = "You are dead...";
      sBannerColor = {160, 50, 50, 255};
      sReasonColor = {255, 195, 195, 255};
    }
    else
    {
      sTitle = "END";
      sReason = "";
      sBannerColor = {60, 60, 80, 255};
      sReasonColor = {220, 220, 220, 255};
    }

    std::snprintf(sScoreText, sizeof(sScoreText), "Score : %lu", (unsigned long)state.finalScore);

    int totalSec = (state.finalTime > 0.0f) ? (int)state.finalTime : 0;
    int mins = totalSec / 60;
    int secs = totalSec % 60;
    std::snprintf(sTimeText, sizeof(sTimeText), "Time : %02d:%02d", mins, secs);
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (User::Fade::isBusy()) return;

    if (data->inputLockTimer > 0.0f)
    {
      data->inputLockTimer -= deltaTime;
      return;
    }

    auto inp = joypad_get_inputs(JOYPAD_PORT_1);
    float sy = inp.stick_y / data->stickMax;

    if (data->stickNeutral)
    {
      if (sy < -0.5f)
      {
        data->selectionID += 1;
        data->stickNeutral = false;
      }
      else if (sy > 0.5f)
      {
        data->selectionID -= 1;
        data->stickNeutral = false;
      }
    }
    else if (sy > -0.25f && sy < 0.25f)
    {
      data->stickNeutral = true;
    }

    if (data->selectionID >= BTN_COUNT) data->selectionID = 0;
    if (data->selectionID < 0) data->selectionID = BTN_COUNT - 1;

    auto btns = joypad_get_buttons_pressed(JOYPAD_PORT_1);
    if (btns.a || btns.start)
    {
      User::resetRunEndState();
      User::resetLevelEnemyMemory();

      if (data->selectionID == BTN_RETRY)
      {
        User::Fade::toScene(SCENE_GAME, 0.4f, 0.4f);
      }
      else
      {
        User::Fade::toScene(SCENE_TITLE, 0.4f, 0.4f);
      }
    }
  }

  void draw(Object& obj, Data *data, float deltaTime)
  {
    const int screenW = display_get_width();
    const int screenH = display_get_height();

    const int panelW = 240;
    const int panelH = 190;
    const int panelX = (screenW - panelW) / 2;
    const int panelY = (screenH - panelH) / 2;
    const int bannerH = 36;

    const int btnWidth = 140;
    const int btnHeight = 26;
    const int btnSpacing = 10;
    const int border = 3;
    const int totalBtnH = BTN_COUNT * btnHeight + (BTN_COUNT - 1) * btnSpacing;
    const int btnStartX = (screenW - btnWidth) / 2;
    const int btnStartY = panelY + panelH - totalBtnH - 14;

    DrawLayer::use2D();
    rdpq_sync_pipe();

    rdpq_set_mode_fill({18, 20, 28, 255});
    rdpq_fill_rectangle(0, 0, screenW, screenH);

    rdpq_set_fill_color({32, 36, 48, 255});
    rdpq_fill_rectangle(panelX, panelY, panelX + panelW, panelY + panelH);

    rdpq_set_fill_color(sBannerColor);
    rdpq_fill_rectangle(panelX, panelY, panelX + panelW, panelY + bannerH);

    for (int8_t i = 0; i < BTN_COUNT; ++i)
    {
      const int x0 = btnStartX;
      const int y0 = btnStartY + i * (btnHeight + btnSpacing);
      const int x1 = x0 + btnWidth;
      const int y1 = y0 + btnHeight;

      if (i == data->selectionID)
      {
        rdpq_set_fill_color({255, 255, 0, 255});
        rdpq_fill_rectangle(x0 - border, y0 - border, x1 + border, y1 + border);
      }

      rdpq_set_fill_color({40, 125, 65, 255});
      rdpq_fill_rectangle(x0, y0, x1, y1);
    }

    DrawLayer::useDefault();

    if (BitmapText::begin())
    {
      BitmapText::drawLine(
        sTitle,
        (float)panelX,
        (float)panelY + (bannerH - 16.0f) * 0.5f,
        2.0f,
        RGBA32(255, 255, 255, 255),
        BitmapText::Align::Center,
        (float)panelW 
      );

      if (sReason[0] != '\0')
      {
        BitmapText::drawWrapped(
          sReason,
          (float)(panelX + 10),
          (float)(panelY + 46),
          (float)(panelW - 20),
          1.0f,
          sReasonColor
        );
      }

      BitmapText::drawLine(
        sScoreText,
        (float)panelX,
        (float)(panelY + 70),
        1.0f,
        RGBA32(255, 255, 255, 255),
        BitmapText::Align::Center,
        (float)panelW
      );

      BitmapText::drawLine(
        sTimeText,
        (float)panelX,
        (float)(panelY + 88),
        1.0f,
        RGBA32(195, 205, 225, 255),
        BitmapText::Align::Center,
        (float)panelW
      );

      for (int8_t i = 0; i < BTN_COUNT; ++i)
      {
        const char *label = (i == BTN_RETRY) ? "RETRY" : "MENU";
        const float y0 = (float)(btnStartY + i * (btnHeight + btnSpacing));
        BitmapText::drawLine(
          label,
          (float)btnStartX,
          y0 + (btnHeight - 8.0f) * 0.5f,
          1.0f,
          RGBA32(255, 255, 255, 255),
          BitmapText::Align::Center,
          (float)btnWidth
        );
      }

      BitmapText::end();
    }
  }
}
