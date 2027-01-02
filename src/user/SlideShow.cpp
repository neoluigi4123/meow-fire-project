#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "Fade.h"

namespace P64::Script::C9C723DA8EE78B90
{
  constexpr int SLIDE_COUNT = 4;
  constexpr uint16_t SCENE_TUTORIAL = 5;
  constexpr float SCENE_FADE_TIME = 0.5f;

  static sprite_t* g_slideSprite = nullptr;
  static int g_loadedSlide = -1;

  static void releaseSlideSprite()
  {
    if (g_slideSprite)
    {
      rspq_wait();
      sprite_free(g_slideSprite);
      g_slideSprite = nullptr;
    }
    g_loadedSlide = -1;
  }

  P64_DATA(
    [[P64::Name("Slide Duration (s)"), P64::Range(0.1, 10.0)]]
    float slideDuration = 3.0f;
    [[P64::Name("Slide Scale"), P64::Range(0.5, 5.0)]]
    float slideScale = 3.0f;
    [[P64::Name("Slide Fade (s)"), P64::Range(0.05, 1.0)]]
    float slideFade = 0.2f; // fade out and fade in each take this long

    bool changingSlide = false;

    int currSlide = 0;
    float elapsedTime = 0.0f;
  );

  void init(Object& obj, Data *data)
  {
    releaseSlideSprite();
    if (data->slideScale <= 0.0f) data->slideScale = 3.0f;
    if (data->slideFade <= 0.0f) data->slideFade = 0.2f;
    data->changingSlide = false;
    data->currSlide = 0;
    data->elapsedTime = 0.0f;

    User::Fade::setBlack();
    User::Fade::gHoldFrames = User::Fade::HOLD_FRAMES_AFTER_LOAD;
    User::Fade::in(SCENE_FADE_TIME);
  }

  void destroy(Object& obj, Data *data)
  {
    releaseSlideSprite();
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (User::Fade::gScenePending) return;

    // A skips the rest of the slide show
    if (joypad_get_buttons_pressed(JOYPAD_PORT_1).a)
    {
      User::Fade::toScene(SCENE_TUTORIAL, SCENE_FADE_TIME, SCENE_FADE_TIME);
      return;
    }

    if (data->changingSlide)
    {
      // Swap the slide while the screen is fully covered
      if (User::Fade::isBlack())
      {
        data->currSlide += 1;
        data->elapsedTime = 0.0f;
        data->changingSlide = false;
        User::Fade::in(data->slideFade);
      }
      return;
    }

    if (!User::Fade::isIdle()) return; // only count time while the slide is fully visible

    data->elapsedTime += deltaTime;
    if (data->elapsedTime < data->slideDuration) return;

    if (data->currSlide + 1 >= SLIDE_COUNT)
    {
      User::Fade::toScene(SCENE_TUTORIAL, SCENE_FADE_TIME, SCENE_FADE_TIME);
    }
    else
    {
      data->changingSlide = true;
      User::Fade::out(data->slideFade);
    }
  }

  void fixedUpdate(Object& obj, Data *data, float fixedDeltaTime)
  {
    // this is called on the fixed physics timestep before collision/physics are stepped
  }

  void draw(Object& obj, Data *data, float deltaTime)
  {
    if (data->currSlide >= 0 && data->currSlide < SLIDE_COUNT)
    {
      if (g_loadedSlide != data->currSlide)
      {
        releaseSlideSprite();
        char path[64];
        std::snprintf(path, sizeof(path), "rom:/Textures/Intro_Cards/T_Intro_Card_%d.sprite", data->currSlide+1);
        g_slideSprite = sprite_load(path);
        g_loadedSlide = data->currSlide;
      }

      if (g_slideSprite)
      {
        P64::DrawLayer::use2D();
        rdpq_set_mode_standard();
        rdpq_mode_filter(FILTER_POINT);
        rdpq_mode_combiner(RDPQ_COMBINER_TEX);
        rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);

        rdpq_blitparms_t parms{};
        parms.scale_x = data->slideScale;
        parms.scale_y = data->slideScale;

        // draws the slide in center
        float x = (display_get_width() - g_slideSprite->width * data->slideScale) * 0.5f;
        float y = (display_get_height() - g_slideSprite->height * data->slideScale) * 0.5f;
        rdpq_sprite_blit(g_slideSprite, x, y, &parms);

        P64::DrawLayer::useDefault();
      }
    }
  }

  void onEvent(Object& obj, Data *data, const ObjectEvent &event)
  {
    // generic events an object can receive
    switch(event.type)
    {
      case EVENT_TYPE_READY: // object is fully initialized, no update call has happened yet
      break;
      case EVENT_TYPE_ENABLE: // object got enabled
      break;
      case EVENT_TYPE_DISABLE: // object got disabled
      break;

      // you can check for your own custom types here too
    }
  }

  void onCollision(Object& obj, Data *data, const Coll::CollEvent& event)
  {
    // collision callbacks, only used if any collider is attached
  }
}
