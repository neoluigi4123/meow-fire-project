#pragma once
#include <libdragon.h>
#include "scene/sceneManager.h"
#include "scene/globalState.h"

namespace P64::User::Fade
{
  enum class State : uint8_t
  {
    IDLE,
    FADING_OUT,
    BLACK,
    FADING_IN,
  };

  // dt is clamped so a long frame (e.g. asset loading) doesn't skip the fade
  inline constexpr float MAX_DELTA = 1.0f / 20.0f;
  // frames to stay covered after a scene load before fading in
  inline constexpr uint8_t HOLD_FRAMES_AFTER_LOAD = 2;
  inline constexpr float DEFAULT_DURATION = 0.3f;

  inline State gState = State::IDLE;
  inline float gAlpha = 0.0f;
  inline float gSpeed = 1.0f / DEFAULT_DURATION;
  inline color_t gColor = {0, 0, 0, 255};

  // scene change requested with toScene(), loaded once the screen is covered
  inline bool gScenePending = false;
  inline uint16_t gPendingSceneId = 0;
  inline float gSceneFadeInDuration = DEFAULT_DURATION;
  inline uint8_t gHoldFrames = 0;

  inline float durationToSpeed(float duration)
  {
    return duration > 0.0f ? 1.0f / duration : 1000.0f;
  }

  /// Fades from the current alpha to fully covered.
  inline void out(float duration = DEFAULT_DURATION, color_t color = {0, 0, 0, 255})
  {
    gColor = color;
    gSpeed = durationToSpeed(duration);
    gState = (gAlpha >= 1.0f) ? State::BLACK : State::FADING_OUT;
  }

  /// Fades from the current alpha back to transparent.
  inline void in(float duration = DEFAULT_DURATION)
  {
    gSpeed = durationToSpeed(duration);
    gState = (gAlpha <= 0.0f) ? State::IDLE : State::FADING_IN;
  }

  /// Covers the screen instantly (e.g. right before a load).
  inline void setBlack(color_t color = {0, 0, 0, 255})
  {
    gColor = color;
    gAlpha = 1.0f;
    gState = State::BLACK;
  }

  /// Removes the fade instantly.
  inline void clear()
  {
    gAlpha = 0.0f;
    gState = State::IDLE;
    gScenePending = false;
  }

  inline bool isBlack() { return gState == State::BLACK; }
  inline bool isIdle()  { return gState == State::IDLE; }
  inline bool isBusy()  { return gState != State::IDLE || gScenePending; }
  inline float getAlpha() { return gAlpha; }

  inline void toScene(uint16_t sceneId, float outDuration = DEFAULT_DURATION,
                      float inDuration = DEFAULT_DURATION, color_t color = {0, 0, 0, 255})
  {
    if (gScenePending) return; // a transition is already running
    gScenePending = true;
    gPendingSceneId = sceneId;
    gSceneFadeInDuration = inDuration;
    out(outDuration, color);
  }

  /// Same as toScene() but reloads the current scene.
  inline void reloadScene(float outDuration = DEFAULT_DURATION,
                          float inDuration = DEFAULT_DURATION, color_t color = {0, 0, 0, 255})
  {
    if (gScenePending) return;
    gScenePending = true;
    gPendingSceneId = 0xFFFF; // marker: reload instead of load
    gSceneFadeInDuration = inDuration;
    out(outDuration, color);
  }

  /// Call from the SCENE_UPDATE global hook.
  inline void update(float deltaTime)
  {
    if (deltaTime > MAX_DELTA) deltaTime = MAX_DELTA;

    switch (gState)
    {
      case State::FADING_OUT:
        gAlpha += gSpeed * deltaTime;
        if (gAlpha >= 1.0f)
        {
          gAlpha = 1.0f;
          gState = State::BLACK;
        }
        break;

      case State::FADING_IN:
        if (gHoldFrames > 0) { --gHoldFrames; break; }
        gAlpha -= gSpeed * deltaTime;
        if (gAlpha <= 0.0f)
        {
          gAlpha = 0.0f;
          gState = State::IDLE;
        }
        break;

      default: break;
    }

    // screen is covered: do the deferred scene load (happens at the end of this frame)
    if (gScenePending && gState == State::BLACK)
    {
      if (gPendingSceneId == 0xFFFF) SceneManager::reload();
      else SceneManager::load(gPendingSceneId);
    }
  }

  /// Call from the SCENE_POST_LOAD global hook.
  inline void onSceneLoaded()
  {
    if (!gScenePending) return;
    gScenePending = false;

    gAlpha = 1.0f;
    gHoldFrames = HOLD_FRAMES_AFTER_LOAD;
    in(gSceneFadeInDuration);
  }

  /// Call from the SCENE_DRAW_2D global hook.
  inline void draw()
  {
    if (gAlpha <= 0.0f) return;

    float a = gAlpha > 1.0f ? 1.0f : gAlpha;
    color_t c = gColor;
    c.a = (uint8_t)(a * 255.0f + 0.5f);

    rdpq_mode_push();
      rdpq_set_mode_standard();
      rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
      rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
      rdpq_set_prim_color(c);
      rdpq_fill_rectangle(0, 0, (float)P64::state.screenSize[0], (float)P64::state.screenSize[1]);
    rdpq_mode_pop();
  }
}
