#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "CharacterData.h"
#include "levelHandlerData.h"
#include <cmath>

namespace P64::Script::CBBAF6A015EBFA68
{
  P64_DATA(
    float baseY = 0.0f;
    float animTimer = 0.0f;

    [[P64::Name("Life added")]]
    uint32_t lifeAdded = 10;
    [[P64::Name("Zoomies Gauge Added"), P64::Range(0.0f, 1.0f)]]
    float zoomiesGaugeAdded = 0.0f;
  );

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void destroy(Object& obj, Data *data)
  {
    // clean-up, this is called when the object gets deleted
  }

  void init(Object& obj, Data *data)
  {
    data->baseY = obj.pos.y;
    data->animTimer = 0.0f;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (!gPlayerObj) return;
    auto* playerData = gPlayerObj->getScriptData<User::CharacterData>();
    if (!playerData) return;

    const float dx = obj.pos.x - gPlayerX;
    const float dz = obj.pos.z - gPlayerZ;
    const float dist = std::sqrt(dx * dx + dz * dz);

    if (dist < 1.0f) {
      playerData->life += data->lifeAdded; // Cap is already handled in Character.cpp update()
      if (data->zoomiesGaugeAdded > 0.0f)
        gZoomiesGaugeGain += data->zoomiesGaugeAdded;
      if (User::gCurrentRoomData && User::gCurrentRoomData->healObjectId == obj.id)
        User::markRoomHealTaken(User::gCurrentRoomData->saveIndex);
      obj.remove();
      return;
    }

    // Small idle anim
    data->animTimer += deltaTime;

    constexpr float rotSpeed = 2.0f;   // radians per second
    constexpr float bobSpeed = 3.0f;   // radians per second
    constexpr float bobHeight = 0.15f; // amplitude in world units

    fm_quat_from_euler_zyx(&obj.rot, 0.0f, data->animTimer * rotSpeed, 0.0f);
    obj.pos.y = data->baseY + std::sin(data->animTimer * bobSpeed) * bobHeight;
  }

  void fixedUpdate(Object& obj, Data *data, float fixedDeltaTime)
  {
    // this is called on the fixed physics timestep before collision/physics are stepped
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
