#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/animModel.h"
#include "scene/components/charBody.h"
#include "CharacterData.h"
#include "E_catAIData.h"
#include <cmath>
#include <cstdint>

namespace{
  constexpr float PI = 3.14159265f;
  constexpr float TWO_PI = 6.2831853f;

  static inline void setAnim(P64::Object &obj, int16_t idx)
  {
    if (auto *anim = obj.getComponent<P64::Comp::AnimModel>()) {
      if (anim->getMainAnim() != anim->getAnim(idx)) anim->setMainAnim(idx);
    }
  }

  inline float wrapAngle(float a)
  {
    while (a > PI) a -= TWO_PI;
    while (a < -PI) a += TWO_PI;
    return a;
  }

  inline float nextRand01(uint32_t &state)
  {
    state = state * 1664225u + 1013904223u;
    return static_cast<float>((state >> 8) & 0x00FFFFFFu) / 16777215.0f;
  }

  inline void applyYaw(P64::Object &obj, float yaw, float offset)
  {
    float half = (yaw + offset) * 0.5f;
    obj.rot = { 0.0f, std::sin(half), 0.0f, std::cos(half) };
  }

  inline void turnToward(float &yaw, float turnSpeed, float dx, float dz, float dt)
  {
    if (dx * dx + dz * dz < 0.0001f) return;
    float targetYaw = std::atan2(dx, dz);
    float diff = wrapAngle(targetYaw - yaw);
    float maxStep = turnSpeed * dt;
    if (std::fabs(diff) <= maxStep) yaw = targetYaw;
    else yaw += (diff > 0.0f ? maxStep : -maxStep);
  }

  inline void moveXZ(P64::Object &obj, float vx, float vz, float dt)
  {
    if (auto *charComp = obj.getComponent<P64::Comp::CharBody>()) {
      auto &body = charComp->getBody();
      body.inputVelocity = { vx, 0.0f, vz };
      body.moveAndSlide(dt);
    }else{
      obj.pos.x += vx * dt;
      obj.pos.z += vz * dt;
    }
  }
}


namespace P64::Script::CE143AA179F014DE
{
  P64_DATA_TYPE(User::E_catAIData);

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void init(Object& obj, Data *data)
  {
    // initialization, this is called once when the object spawns
    if (data->startLife <= 0.0f) data->startLife = 5.0f;
    if (data->hitRange <= 0.0f) data->hitRange = 3.0f;
    if (data->damage <= 0.0f) data->damage = 1.0f;

    if (data->moveSpeed <= 0.0f) data->moveSpeed = 6.5f;
    if (data->patrolSpeed <= 0.0f) data->patrolSpeed = 3.5f;
    if (data->dashSpeed <= 0.0f) data->dashSpeed = 12.5f;
    if (data->turnSpeed <= 0.0f) data->turnSpeed = 11.0f;
    if (data->aggroRange <= 0.0f) data->aggroRange = 12.0f;
    if (data->loseRange <= 0.0f) data->loseRange = 18.0f;
    if (data->stopDist <= 0.0f) data->stopDist = 1.1f;
    if (data->patrolRadius <= 0.0f) data->patrolRadius = 5.5f;

    data->life = data->startLife;
    data->homeX = obj.pos.x;
    data->homeZ = obj.pos.z;
    data->targetX = obj.pos.x;
    data->targetZ = obj.pos.z;
    data->stateTimer = 0.4f;
    data->hitCooldown = 0.4f;
    data->aiPhase = 0;

    data->rngState = static_cast<uint32_t>(std::fabs(obj.pos.x * 73856093.0f + obj.pos.z * 19349663.0f)) | 1u;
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

    //int attack = playerData->attack;

    if (data->hitCooldown > 0.0f) data->hitCooldown -= deltaTime;

    float toPlayerX = playerObj->pos.x - obj.pos.x;
    float toPlayerZ = playerObj->pos.z - obj.pos.z;
    float playerDist = std::sqrt(toPlayerX * toPlayerX + toPlayerZ * toPlayerZ);

    float vx = 0.0f;
    float vz = 0.0f;

    switch(data->behavior)
    {
      case 0:
      {
        float dist = (playerDist > 0.001f) ? playerDist : 0.001f;
        float nx = toPlayerX / dist;
        float nz = toPlayerZ / dist;

        turnToward(data->yaw, data->turnSpeed, toPlayerX, toPlayerZ, deltaTime);

        float pFwdX = std::sin(gPlayerYaw);
        float pFwdZ = std::cos(gPlayerYaw);
        float fromPX = -nx;
        float fromPZ = -nz;
        float aimDot = pFwdX * fromPX + pFwdZ * fromPZ;
        bool threat = (playerData->attack > 0) || (aimDot >= 0.65f);

        data->stateTimer -= deltaTime;

        if (threat) {
          float cross = pFwdX * fromPZ - pFwdZ * fromPX;
          data->aiPhase = (cross >= 0.0f) ? -1 : 1;
          data->stateTimer = 0.45f;
        } else if (data->stateTimer <= 0.0f) {
          data->aiPhase = (data->aiPhase >= 0) ? -1 : 1;
          data->stateTimer = 1.2f + nextRand01(data->rngState) * 1.4f;
        }

        float strafeDir = (data->aiPhase >= 0) ? 1.0f : -1.0f;
        float sideX = -nz * strafeDir;
        float sideZ =  nx * strafeDir;

        float desiredDist = data->hitRange + 0.6f;
        float radialPush = 0.0f;
        if (playerDist > desiredDist + 0.5f)      radialPush =  0.65f;
        else if (playerDist < desiredDist - 0.5f) radialPush = -0.75f;

        float moveX = sideX + nx * radialPush;
        float moveZ = sideZ + nz * radialPush;
        float moveLen = std::sqrt(moveX * moveX + moveZ * moveZ);
        if (moveLen > 0.001f) {
          moveX /= moveLen;
          moveZ /= moveLen;
        }

        float speed = threat ? (data->moveSpeed * 1.25f) : data->patrolSpeed;
        vx = moveX * speed;
        vz = moveZ * speed;
        break;
      }

      case 1:
      {
        if (data->aiPhase == 0) {
          if (playerDist <= data->aggroRange) {
            data->aiPhase = 1;
          } else {
            float hx = data->homeX - obj.pos.x;
            float hz = data->homeZ - obj.pos.z;
            float hd = std::sqrt(hx * hx + hz * hz);
            if (hd > 0.5f) {
              turnToward(data->yaw, data->turnSpeed, hx, hz, deltaTime);
              vx = (hx / hd) * data->patrolSpeed;
              vz = (hz / hd) * data->patrolSpeed;
            }
          }
        } else {
          if (playerDist > data->loseRange) {
            data->aiPhase = 0;
          } else if (playerDist > data->stopDist) {
            turnToward(data->yaw, data->turnSpeed, toPlayerX, toPlayerZ, deltaTime);
            vx = (toPlayerX / playerDist) * data->moveSpeed;
            vz = (toPlayerZ / playerDist) * data->moveSpeed;
          } else {
            turnToward(data->yaw, data->turnSpeed, toPlayerX, toPlayerZ, deltaTime);
          }
        }
        break;
      }

      case 2:
      {
        if (data->aiPhase == 0) {
          if (playerDist > 4.5f) {
          turnToward(data->yaw, data->turnSpeed, toPlayerX, toPlayerZ, deltaTime);
          vx = (toPlayerX / playerDist) * data->moveSpeed;
          vz = (toPlayerZ / playerDist) * data->moveSpeed;
        } else {
          data->aiPhase = 1;
          data->stateTimer = 0.35f;
        } 
      } else if (data->aiPhase == 1) {
        turnToward(data->yaw, data->turnSpeed * 1.5f, toPlayerX, toPlayerZ, deltaTime);
        data->stateTimer -= deltaTime;
        if (data->stateTimer <= 0.0f) {
          float len = (playerDist > 0.001f) ? playerDist : 1.0f;
          data->dirX = toPlayerX / len;
          data->dirZ = toPlayerZ / len;
          data->yaw = std::atan2(data->dirX, data->dirZ);
          data->stateTimer = 0.40f;
          data->aiPhase = 2;
        }
        else if (data->aiPhase == 2) {
          vx = data->dirX * data->dashSpeed;
          vz = data->dirZ * data->dashSpeed;
          data->stateTimer -= deltaTime;
          if (data->stateTimer <= 0.0f) {
            data->stateTimer = 0.65f;
            data->aiPhase = 3;
          }
        }else{
          data->stateTimer -= deltaTime;
          if (data->stateTimer <= 0.0f) {
            data->aiPhase = 0;
          }
        }
        break;
      }
    }

    moveXZ(obj, vx, vz, deltaTime);
    applyYaw(obj, data->yaw, data->modelYawOffset);

    float toX = obj.pos.x - gPlayerX;
    float toZ = obj.pos.z - gPlayerZ;
    float dist = std::sqrt(toX * toX + toZ * toZ);

    if (playerData->attack > 0 && data->hitCooldown <= 0.0f && dist <= data->hitRange) {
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
