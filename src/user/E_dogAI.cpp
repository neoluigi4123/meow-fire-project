#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/animModel.h"
#include "CharacterData.h"
#include "E_dogAIData.h"
#include <cmath>

namespace P64::Script::CC5C799850628C1C
{
  P64_DATA_TYPE(User::E_dogAIData);

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void init(Object& obj, Data *data)
  {
    // initialization, this is called once when the object spawns
    if (data->startLife <= 0.0f) data->startLife = 10.0f;
    if (data->hitRange <= 0.0f) data->hitRange = 3.0f;
    if (data->damage <= 0.0f) data->damage = 1.0f;

    data->life = data->startLife;
  }

  void destroy(Object& obj, Data *data)
  {
    // clean-up, this is called when the object gets deleted
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    // this is called once every frame, put your main logic here

    Object* playerObj = data->player.get();
    if (!playerObj) playerObj = gPlayerObj;
    if (!playerObj) return;

    auto* playerData = playerObj->getScriptData<User::CharacterData>();
    if (!playerData) return;

    int attack = playerData->attack;
    if (attack != 1) return;

    float toX = obj.pos.x - gPlayerX;
    float toZ = obj.pos.z - gPlayerZ;
    float dist = std::sqrt(toX * toX + toZ * toZ);

    if (dist <= data->hitRange) {
      bool facing = (dist < 0.001f);
      if (!facing) {
        float fwdX = std::sin(gPlayerYaw);
        float fwdZ = std::cos(gPlayerYaw);
        float dot = fwdX * (toX / dist) + fwdZ * (toZ / dist);
        if (dot >= 0.55f) {
          facing = true;
        }
      }

      if (facing) {
        data->life -= data->damage;
        if (data->life <= 0.0f) {
          obj.remove();
          return;
        }
      }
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