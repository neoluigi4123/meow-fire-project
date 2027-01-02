#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "renderer/drawLayer.h"
#include "bitmapTextData.h"
#include "Fade.h"

namespace P64::Script::C25322D0EB40CBB5
{
  enum Part : uint8_t { PART_LOGOS, PART_TEAM };

  struct Logo
  {
    const char* path;
    float x, y;
  };

  constexpr Logo LOGOS[] = {
    { "rom:/Textures/Splash/REALITY.sprite", 40.0f,  40.0f }, // og resolution: 240x80
    { "rom:/Textures/Splash/T3D.sprite", 32.0f, 164.0f }, // 128x40
    { "rom:/Textures/Splash/Pyrite64.sprite", 176.0f, 164.0f }, // 112x40
  };
  constexpr int LOGO_COUNT = sizeof(LOGOS) / sizeof(LOGOS[0]);

  constexpr const char* CAPTION = "Made with Reality Dev Kit";
  constexpr float CAPTION_Y = 128.0f;

  constexpr const char* TEAM_NAME = "The Hachimi Fire Moew Team";
  constexpr float TEAM_SCALE = 2.0f;
  constexpr float TEAM_MARGIN = 32.0f;
  constexpr float TEAM_Y = 102.0f;

  constexpr color_t WHITE = {255, 255, 255, 255};
  constexpr uint16_t SCENE_TITLE = 2;

  static sprite_t* g_logos[LOGO_COUNT] = {};

  static void releaseLogos()
  {
    rspq_wait();
    for (auto &logo : g_logos)
    {
      if (logo) sprite_free(logo);
      logo = nullptr;
    }
  }

  P64_DATA(
    [[P64::Name("Duration (s)"), P64::Range(0.1, 10.0)]]
    float slideDuration = 2.0f;
    [[P64::Name("Fade (s)"), P64::Range(0.05, 2.0)]]
    float slideFade = 0.5f;

    uint8_t part = 0;
    bool leaving = false;
    float elapsedTime = 0.0f;
  );

  void init(Object& obj, Data *data)
  {
    data->part = PART_LOGOS;
    data->leaving = false;
    data->elapsedTime = 0.0f;

    for (int i = 0; i < LOGO_COUNT; ++i) g_logos[i] = sprite_load(LOGOS[i].path);

    User::Fade::setBlack();
    User::Fade::gHoldFrames = User::Fade::HOLD_FRAMES_AFTER_LOAD;
    User::Fade::in(data->slideFade);
  }

  void destroy(Object& obj, Data *data)
  {
    releaseLogos();
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (User::Fade::gScenePending) return;

    if (data->leaving)
    {
      if (User::Fade::isBlack())
      {
        releaseLogos();
        data->part = PART_TEAM;
        data->leaving = false;
        data->elapsedTime = 0.0f;
        User::Fade::in(data->slideFade);
      }
      return;
    }

    if (!User::Fade::isIdle()) return;

    data->elapsedTime += deltaTime;
    if (data->elapsedTime < data->slideDuration) return;

    if (data->part == PART_LOGOS)
    {
      data->leaving = true;
      User::Fade::out(data->slideFade);
    }
    else
    {
      User::Fade::toScene(SCENE_TITLE, data->slideFade, data->slideFade);
    }
  }

  void draw(Object& obj, Data *data, float deltaTime)
  {
    if (data->part == PART_LOGOS)
    {
      DrawLayer::use2D();
      rdpq_set_mode_standard();
      rdpq_mode_filter(FILTER_POINT);
      rdpq_mode_combiner(RDPQ_COMBINER_TEX);
      for (int i = 0; i < LOGO_COUNT; ++i)
      {
        if (g_logos[i]) rdpq_sprite_blit(g_logos[i], LOGOS[i].x, LOGOS[i].y, nullptr);
      }
      DrawLayer::useDefault();

      if (BitmapText::begin())
      {
        BitmapText::drawLine(CAPTION, 0.0f, CAPTION_Y, 1.0f, WHITE, BitmapText::Align::Center, 0.0f, false);
        BitmapText::end();
      }
    }
    else if (BitmapText::begin())
    {
      float width = (float)display_get_width() - TEAM_MARGIN * 2.0f;
      BitmapText::drawWrapped(TEAM_NAME, TEAM_MARGIN, TEAM_Y, width, TEAM_SCALE, WHITE, BitmapText::Align::Center, false);
      BitmapText::end();
    }
  }
}
