#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "smallFireEnnemyData.h"
#include "scene/components/charBody.h"
#include "scene/components/animModel.h"
#include "CharacterData.h"
#include <cmath>

static inline void setAnim(P64::Object &obj, int16_t idx)
{
  if (auto *anim = obj.getComponent<P64::Comp::AnimModel>()) {
    if (anim->getMainAnim() != anim->getAnim(idx)) anim->setMainAnim(idx);
  }
}

namespace P64::Script::CE5A60454AE1A1B4
{
  P64_DATA_TYPE(User::smallFireEnnemyData);

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void init(Object& obj, Data *data)
  {
    // initialization, this is called once when the object spawns
    if (data->startLife <= 0.0f) data->startLife = 2.0f;
    if (data->hitRange <= 0.0f) data->hitRange = 1.5f;
    if (data->damage <= 0.0f) data->damage = 1.0f;

    data->life = data->startLife;
    data->hitCooldown = 0.0f;
    if (data->baseTimer <= 0.0f) data->baseTimer = 2.0f;
    float randSigned = (static_cast<float>(std::rand()) / RAND_MAX) * 2.0f - 1.0f;
    data->baseTimer *= 1.0f + 0.5f * randSigned;
    data->timer = 0.0f;
  }

  void destroy(Object& obj, Data *data)
  {
    // clean-up, this is called when the object gets deleted
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    // this is called once every frame, put your main logic here
    setAnim(obj, 0); // Anim '0' is Idle

    auto* cb = obj.getComponent<P64::Comp::CharBody>();
    if (!cb) return;
    auto& body = cb->getBody();

    // Movement routine to move randomly in room
    if (data->timer >= 0.0f)
    {
        data->timer -= deltaTime;
    }
    else {
        // Timer elapsed, we move and reset timer
        float randX = ((static_cast<float>(std::rand()) / RAND_MAX) * 2.0f - 1.0f) * 3.0f;
        float randZ = ((static_cast<float>(std::rand()) / RAND_MAX) * 2.0f - 1.0f) * 3.0f;

        data->moveVel = {
            randX,
            0.0f,
            randZ,
        };

        data->timer = data->baseTimer;
    }

    // Update physics
    data->moveVel = { // We add friction to the slides
        data->moveVel.x * data->friction,
        data->moveVel.y * data->friction,
        data->moveVel.z * data->friction,
    };

    body.inputVelocity = data->moveVel;
    body.moveAndSlide(deltaTime);

    if (data->hitCooldown > 0.0f)
    {
      data->hitCooldown -= deltaTime;
    }

    Object* playerObj = data->player.get();
    if (!playerObj) playerObj = gPlayerObj;
    if (!playerObj) return;

    auto* playerData = playerObj->getScriptData<User::CharacterData>();
    if (!playerData) return;

    float toX = obj.pos.x - gPlayerX;
    float toZ = obj.pos.z - gPlayerZ;
    float dist = std::sqrt(toX * toX + toZ * toZ);

    // 1 = Passive Bounce Mode
    if (playerData->zoomies && data->hitCooldown <= 0.0f)
    {
      if (dist <= data->hitRange)
      {
        data->hitCooldown = 0.35f;
        data->life -= data->damage;
        if (data->life <= 0.0f)
        {
          obj.remove();
          return;
        }
      }
    }

    int attack = playerData->attack;
    bool facing = (dist < 0.001f);
    switch (attack)
    {
      case 1: // normal tack tack
      {
        if (dist <= data->hitRange)
        {
          if (!facing) {
            float fwdX = std::sin(gPlayerYaw);
            float fwdZ = std::cos(gPlayerYaw);
            float dot = fwdX * (toX / dist) + fwdZ * (toZ / dist);
            if (dot >= 0.55f)
            {
              facing = true;
            }
          }
        }

        if (facing)
        {
          data->life -= data->damage;
          if (data->life <= 0.0f)
          {
            obj.remove();
            return;
          }
        }
        break;
      }
      
      case 2: // spill watur (nooooo)
      {
        float waterRange = data->hitRange * 2.0f;
        if (dist <= waterRange)
        {
          float fwdX = std::sin(gPlayerYaw);
          float fwdZ = std::cos(gPlayerYaw);
          float dot = (dist < 0.001f) ? 1.0f : (fwdX * (toX / dist) + fwdZ * (toZ / dist));
          if (dot >= 0.70f) {
            data->life -= data->damage;
            if (data->life <= 0.0f)
            {
              obj.remove();
              return;
            }
          }
        }
        break;
      }

      case 3: // BOUNCEEEEEEEEEEEEEEEEEEEEEEEEEEEEYYYYY
      {
        if (dist <= data->hitRange && data->hitCooldown <= 0.0f && playerData->speed >= 13.0f)
        {
          data->hitCooldown = 0.35f;
          data->life -= data->damage;
          if (data->life <= 0.0f)
          {
            obj.remove();
            return;
          }
        }
        break;
      }

      default:
        break;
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
