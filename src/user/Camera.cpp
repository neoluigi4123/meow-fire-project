#include "script/userScript.h"
#include "scene/sceneManager.h"  
#include "CharacterData.h"
#include <cmath>

namespace P64::Script::CACAFE243E551136
{
  P64_DATA(
    // Put your arguments and runtime values bound to an object here.
    // If you need them to show up in the editor, add a [[P64::Name("...")]] attribute.
    //
    // Types that can be set in the editor:
    // - uint8_t, int8_t, uint16_t, int16_t, uint32_t, int32_t
    // - float
    // - bool (checkbox)
    // - color_t (color picker, default e.g. `color_t tint = {255, 0, 0, 255};`)
    // - fm_vec3_t, fm_quat_t
    // - AssetRef<sprite_t>
    // - ObjectRef
    //
    // For numbers you can add [[P64::Range(0, 10)]] to edit them as a slider,
    // or [[P64::Min(0)]] / [[P64::Max(10)]] to only clamp the entered value.
    //
    // For unsigned integers (uint8_t/uint16_t/uint32_t) you can add a
    // [[P64::Bitmask("0=Fire, 1=Water, 2=Earth")]] attribute to edit them as a
    // named multi-select of bits instead of a plain number.
    //
    // [[P64::Group("Your Name")]] puts this and all following members into a group.
    // Until the next or an empty group ends it.
    //
    // Other types can be used but are not exposed in the editor.

    [[P64::Name("Player")]]
    ObjectRef player;
    [[P64::Name("Step X")]]
    float stepX = 10.0f;
    [[P64::Name("Step Z")]]
    float stepZ = 10.0f;
    [[P64::Name("Slide Speed")]]
    float slideSpeed = 8.0f;
    [[P64::Name("Default_FOV")]]
    float baseFOV = 100.0f;
    [[P64::Name("FOV Lerp")]]
    float camBlend = 5.0f;
    
    fm_vec3_t initialPos;
    float curX;
    float curZ;
  );

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void init(Object& obj, Data *data)
  {
    // initialization, this is called once when the object spawns
    data->initialPos = obj.pos;
    data->curX = 0.0f;
    data->curZ = 0.0f;
  }

  void destroy(Object& obj, Data *data)
  {
    // clean-up, this is called when the object gets deleted
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    // this is called once every frame, put your main logic here
    Object* playerObj = data->player.get();
    if (!playerObj) return;

    auto* playerData = playerObj->getScriptData<User::CharacterData>();
    if (!playerData) return;

    float playerSpeed = std::sqrt(playerData->velX * playerData->velX + playerData->velZ * playerData->velZ);
    bool zoomies = playerData->zoomies;

    fm_vec3_t playerPos = playerObj->pos;
    float targetGridX = floorf((playerPos.x + data->stepX / 2) / data->stepX);
    float targetGridZ = floorf((playerPos.z + data->stepX / 2)/ data->stepZ);
    
    float tarFOV = (data->baseFOV + (playerSpeed + 1) * 1.0f) * 3.14159265f / 180.0f;
    auto& cam = obj.getScene().getActiveCamera();
    float prevFOV = cam.fov;
    float t = 1.0f - std::exp(-data->camBlend * deltaTime);
    float newFOV = prevFOV + (tarFOV - prevFOV) * t;
    cam.setPerspective(newFOV);

    float slideSpeedFactor = 0.0f;
    if (zoomies) { slideSpeedFactor = 1.5; }

    float blend = (data->slideSpeed + slideSpeedFactor) * deltaTime;
    if (blend > 1.0f)
    {
        blend = 1.0f;
    }

    // Apply position to camera
    data->curX += (targetGridX - data->curX) * blend;
    data->curZ += (targetGridZ - data->curZ) * blend;

    obj.pos.x = data->initialPos.x + (data->curX * data->stepX);
    obj.pos.z = data->initialPos.z + (data->curZ * data->stepZ);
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
