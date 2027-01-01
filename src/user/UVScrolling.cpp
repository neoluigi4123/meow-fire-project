#include "script/userScript.h"
#include "scene/components/animModel.h"
#include "scene/components/model.h"
#include "renderer/material.h"
#include <cmath>

namespace P64::Script::C73E2C69D8826E99
{
  P64_DATA(
    [[P64::Name("X Scroll Speed")]]
    float xScrollSpeed = 1.0f;
    [[P64::Name("Y Scroll Speed")]]
    float yScrollSpeed = 1.0f;
  );

  constexpr uint8_t MATERIAL_PLACEHOLDER_COUNT = 8;

  static void scrollTiledXY(P64::Renderer::MaterialInstance& material, float amountX, float amountY)
  {
    for (uint8_t slot = 0; slot < MATERIAL_PLACEHOLDER_COUNT; ++slot)
    {
      auto *placeholder = material.getPlaceholder(slot);
      if (!placeholder ||
          placeholder->tile.phType != P64::Renderer::Material::Tile::PlaceholderType::TILE)
        continue;

      const float periodX = static_cast<float>(placeholder->tile.s.repeat) / 16.0f;
      const float periodY = static_cast<float>(placeholder->tile.t.repeat) / 16.0f;
      bool changed = false;

      if (periodX > 0.0f)
      {
        float offsetX = static_cast<float>(placeholder->tile.s.offset) / 64.0f;
        offsetX = std::fmod(offsetX + amountX, periodX);
        if (offsetX < 0.0f) offsetX += periodX;
        placeholder->tile.s.setOffset(offsetX);
        changed = true;
      }

      if (periodY > 0.0f)
      {
        float offsetY = static_cast<float>(placeholder->tile.t.offset) / 64.0f;
        offsetY = std::fmod(offsetY + amountY, periodY);
        if (offsetY < 0.0f) offsetY += periodY;
        placeholder->tile.t.setOffset(offsetY);
        changed = true;
      }

      if (changed) placeholder->update();
    }
  }

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void init(Object& obj, Data *data)
  {
    // initialization, this is called once when the object spawns
  }

  void destroy(Object& obj, Data *data)
  {
    // clean-up, this is called when the object gets deleted
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    const float amountX = data->xScrollSpeed * deltaTime;
    const float amountY = data->yScrollSpeed * deltaTime;
    for (uint32_t i = 0; i < obj.compCount; ++i)
    {
      if (auto *model = obj.getComponent<P64::Comp::Model>(i))
        scrollTiledXY(model->getMatInstance(), amountX, amountY);

      if (auto *animModel = obj.getComponent<P64::Comp::AnimModel>(i))
        scrollTiledXY(animModel->getMatInstance(), amountX, amountY);
    }
  }

  void fixedUpdate(Object& obj, Data *data, float fixedDeltaTime)
  {
    // this is called on the fixed physics timestep before collision/physics are stepped
  }

  void draw(Object& obj, Data *data, float deltaTime)
  {
    // this is called once every frame, and for every active camera.
    // Put your drawing code here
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
