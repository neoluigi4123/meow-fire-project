#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/animModel.h"
#include "GameManagerData.h"

namespace P64::Script::CAAEBE243890DE71
{
  enum BTNType : uint8_t
  {
    BTN_START = 0,      // Scene 5 is tutorial followed by game loop
    BTN_STAFF_ROLL = 1, // Scene 3 is staff roll
    BTN_COUNT
  };

  P64_DATA(
    float stickMax = 0.0f;
    int8_t selectionID = 0;
    bool stickNeutral = 1;
    [[P64::Name("Fire Car")]]
    ObjectRef fireCar;
    int8_t buttonUvSelection = -1;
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

  static void applyButtonUV(Object& obj, Data *data)
  {
    auto *animModel = findButtonsAnimModel(obj, data);
    if (!animModel) return;
    auto *placeholder = animModel->getMatInstance().getPlaceholder(BUTTONS_UV_PLACEHOLDER_SLOT);
    if (!placeholder) return;

    placeholder->tile.phType = P64::Renderer::Material::Tile::PlaceholderType::TILE;
    placeholder->tile.t.setOffset(
      data->selectionID == BTN_STAFF_ROLL ? BUTTONS_ATLAS_HALF_SIZE : 0.0f
    );
    placeholder->tile.t.setRepeat(BUTTONS_ATLAS_HALF_SIZE);
    placeholder->update();
    data->buttonUvSelection = data->selectionID;
  }

  void init(Object& obj, Data *data)
  {
    if (data->stickMax <= 0.0f) data->stickMax = 80.0f;
    data->stickNeutral = 1;
    data->buttonUvSelection = -1;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    // Get stick angle
    auto inp = joypad_get_inputs(JOYPAD_PORT_1);
    float sy = inp.stick_y / data->stickMax;

    if (data->stickNeutral)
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

    if (data->buttonUvSelection != data->selectionID)
      applyButtonUV(obj, data);

    // Check if button A is pressed to enter scene transition
    auto btns = joypad_get_buttons_pressed(JOYPAD_PORT_1);
    if (btns.a)
    {
      switch (data->selectionID)
      {
        case BTN_START:
          SceneManager::load(User::gHasPlayedGameThisSession ? 1 : 5);
          break;
        case BTN_STAFF_ROLL:
          SceneManager::load(3);
          break;
      }
    }
  }

  void onEvent(Object& obj, Data *data, const ObjectEvent &event)
  {
    if (event.type == EVENT_TYPE_READY)
      applyButtonUV(obj, data);
  }

}