#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/animModel.h"
#include "GameManagerData.h"
#include "Fade.h"
#include "Sfx.h"

namespace P64::Script::CAAEBE243890DE71
{
  enum BTNType : uint8_t
  {
    BTN_START = 0,      // Scene 6 is the intro slide show, followed by tutorial (5) then game loop (1)
    BTN_STAFF_ROLL = 1, // Scene 3 is staff roll
    BTN_COUNT
  };

  P64_DATA(
    float stickMax = 0.0f;
    [[P64::Name("Fire Car")]]
    ObjectRef fireCar;
    int8_t selectionID = 0;
    bool stickNeutral = 1;
    int8_t buttonUvSelection = -1;
    [[P64::Group("Fire Car UV Transition"), P64::Name("Step Count (lower = chunkier)"), P64::Range(1, 16)]]
    uint8_t uvTransitionSteps = 4;
    [[P64::Name("Transition Duration (s)"), P64::Range(0.1, 1.0)]]
    float uvTransitionDuration = 0.8f;
    [[P64::Group("")]]
    float buttonUvStartOffset = 0.0f;
    float buttonUvTargetOffset = 0.0f;
    float buttonUvElapsed = 0.0f;
  );

  constexpr uint8_t BUTTONS_UV_PLACEHOLDER_SLOT = 0;
  constexpr float BUTTONS_ATLAS_HALF_SIZE = 32.0f;

  static P64::Comp::AnimModel* findButtonsAnimModel(Object& obj, Data *data)
  {
    Object *car = data->fireCar.get();

    P64::Comp::AnimModel *animModel = nullptr;
    auto findOnObject = [](Object *candidate) -> P64::Comp::AnimModel*
    {
      if (!candidate) return nullptr;

      for (uint32_t i = 0; ; ++i)
      {
        auto *model = candidate->getComponent<P64::Comp::AnimModel>(i);
        if (!model) break;
        if (model->getMatInstance().getPlaceholder(BUTTONS_UV_PLACEHOLDER_SLOT))
          return model;
      }
      return nullptr;
    };

    animModel = findOnObject(car);
    if (!animModel)
    {
      obj.getScene().iterObjectChildren(0, [&](Object *candidate)
      {
        if (!animModel)
          animModel = findOnObject(candidate);
      });
    }

    return animModel;
  }

  static void updateButtonUV(Object& obj, Data *data, float deltaTime)
  {
    auto *animModel = findButtonsAnimModel(obj, data);
    if (!animModel) return;
    auto *placeholder = animModel->getMatInstance().getPlaceholder(BUTTONS_UV_PLACEHOLDER_SLOT);
    if (!placeholder) return;

    bool changed = false;
    if (placeholder->tile.phType != P64::Renderer::Material::Tile::PlaceholderType::TILE)
    {
      placeholder->tile.phType = P64::Renderer::Material::Tile::PlaceholderType::TILE;
      changed = true;
    }

    const uint16_t repeat = static_cast<uint16_t>(BUTTONS_ATLAS_HALF_SIZE * 16.0f);
    if (placeholder->tile.t.repeat != repeat)
    {
      placeholder->tile.t.setRepeat(BUTTONS_ATLAS_HALF_SIZE);
      changed = true;
    }

    if (data->buttonUvSelection != data->selectionID)
    {
      data->buttonUvStartOffset = static_cast<float>(placeholder->tile.t.offset) / 64.0f;
      data->buttonUvTargetOffset =
        data->selectionID == BTN_STAFF_ROLL ? BUTTONS_ATLAS_HALF_SIZE : 0.0f;
      data->buttonUvElapsed = 0.0f;
      data->buttonUvSelection = data->selectionID;
    }

    float offset = data->buttonUvTargetOffset;
    if (data->uvTransitionSteps > 0 && data->uvTransitionDuration > 0.0f)
    {
      if (deltaTime > 0.0f)
        data->buttonUvElapsed += deltaTime;

      if (data->uvTransitionSteps == 1)
      {
        offset = data->buttonUvElapsed >= data->uvTransitionDuration
          ? data->buttonUvTargetOffset
          : data->buttonUvStartOffset;
      }
      else
      {
        uint8_t completedSteps = data->uvTransitionSteps;
        if (data->buttonUvElapsed < data->uvTransitionDuration)
        {
          const float stepDuration =
            data->uvTransitionDuration / data->uvTransitionSteps;
          completedSteps = static_cast<uint8_t>(data->buttonUvElapsed / stepDuration);
        }

        const float progress =
          static_cast<float>(completedSteps) / data->uvTransitionSteps;
        offset = data->buttonUvStartOffset +
          (data->buttonUvTargetOffset - data->buttonUvStartOffset) * progress;
      }
    }
    else
    {
      offset = data->buttonUvTargetOffset;
    }

    const uint16_t targetOffset = static_cast<uint16_t>(offset * 64.0f);
    if (placeholder->tile.t.offset != targetOffset)
    {
      placeholder->tile.t.setOffset(offset);
      changed = true;
    }

    if (changed) placeholder->update();
  }

  static bool isButtonUVTransitioning(const Data *data)
  {
    return data->buttonUvSelection == data->selectionID &&
      data->buttonUvStartOffset != data->buttonUvTargetOffset &&
      data->uvTransitionSteps > 0 &&
      data->uvTransitionDuration > 0.0f &&
      data->buttonUvElapsed < data->uvTransitionDuration;
  }

  void init(Object& obj, Data *data)
  {
    if (data->stickMax <= 0.0f) data->stickMax = 80.0f;
    if (data->uvTransitionSteps == 0) data->uvTransitionSteps = 4;
    if (data->uvTransitionDuration <= 0.0f) data->uvTransitionDuration = 0.8f;
    data->stickNeutral = 1;
    data->buttonUvSelection = -1;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    // Already leaving: ignore inputs, only let the button animation finish
    if (User::Fade::gScenePending)
    {
      updateButtonUV(obj, data, deltaTime);
      return;
    }

    // Get stick angle
    auto inp = joypad_get_inputs(JOYPAD_PORT_1);
    float sy = inp.stick_y / data->stickMax;

    if (isButtonUVTransitioning(data))
    {
      if (sy > -0.25f && sy < 0.25f)
        data->stickNeutral = true;
    }
    else if (data->stickNeutral)
    {
      if (sy < -0.5f) // Stick down -> move down the list
      {
        data->selectionID += 1;
        data->stickNeutral = false;
      }
      else if (sy > 0.5f) // Stick up -> move up the list
      {
        data->selectionID -= 1;
        data->stickNeutral = false;
      }
    }
    else if (sy > -0.25f && sy < 0.25f) // Wait until stick returns near neutral
    {
      data->stickNeutral = true;
    }

    // Wrap around if out of bounds
    if (data->selectionID >= BTN_COUNT) data->selectionID = 0;
    if (data->selectionID < 0) data->selectionID = BTN_COUNT - 1;

    updateButtonUV(obj, data, deltaTime);

    // Check if button A is pressed to enter scene transition
    auto btns = joypad_get_buttons_pressed(JOYPAD_PORT_1);
    if (btns.a)
    {
      switch (data->selectionID)
      {
        case BTN_START:
        {
          // Play the driving to city animation on the car and its glowing part
          // (both are animated models on the same object so rip ToT)
          if (Object* car = data->fireCar.get())
          {
            for (uint32_t i = 0; ; ++i)
            {
              auto* animModel = car->getComponent<P64::Comp::AnimModel>(i);
              if (!animModel) break;

              animModel->setMainAnim(0);
              if (auto* mainAnim = animModel->getMainAnim())
              {
                t3d_anim_set_playing(mainAnim, true);
                t3d_anim_update(mainAnim, 0.0f);
              }
            }
          }
          P64::User::playSfx(
            "Audio/SFX/TitleScreen/titleScreenSiren.wav64"_asset,
            2.0f,
            1.0f
          );
          User::Fade::toScene(User::gHasPlayedGameThisSession ? 1 : 6, 2.0f, 0.5f);
          break;
        }
        case BTN_STAFF_ROLL:
          SceneManager::load(3);
          break;
      }
    }
  }

  void onEvent(Object& obj, Data *data, const ObjectEvent &event)
  {
    if (event.type == EVENT_TYPE_READY)
      updateButtonUV(obj, data, 0.0f);
  }

}