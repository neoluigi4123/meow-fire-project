#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/charBody.h"
#include <cmath>
#include "scene/components/animModel.h"
#include "CharacterData.h"

static float attackAnimTimer = 0.0f;

static float springStep(float current, float target, float &vel, float stiffness, float damping, float dt)
// This calculate per step the change of value to respect bouncy/spring like physics for proper squash n streeeeetch
{
  vel += (target - current) * stiffness * dt;
  float damp = 1.0f - damping * dt;
  if (damp < 0.0f) damp = 0.0f;
  vel *= damp;
  return current + vel * dt;
}

static constexpr int16_t ANIM_RUNNING = 0;
static constexpr int16_t ANIM_JUMP = 1;
static constexpr int16_t ANIM_PUNCH = 2;
static constexpr int16_t ANIM_IDLE = 3;
static constexpr int16_t ANIM_SCARED = 4;

static inline void setAnim(P64::Object &obj, int16_t idx)
{
  if (auto *anim = obj.getComponent<P64::Comp::AnimModel>()) {
    if (anim->getMainAnim() != anim->getAnim(idx)) anim->setMainAnim(idx);
  }
}

static inline void playAnimFromStart(P64::Object &obj, int16_t idx)
{
  if (auto *anim = obj.getComponent<P64::Comp::AnimModel>())
  {
    anim->setMainAnim(idx);
    if (T3DAnim *a = anim->getAnim(idx))
    {
      t3d_anim_set_time(a, 0.0f);
      t3d_anim_set_playing(a, true);
    }
  }
}

namespace P64::Script::C4E8B9D13A5C0760
{
  P64_DATA_TYPE(User::CharacterData);

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void init(Object& obj, Data *data)
  {
    // initialization, this is called once when the object spawns
    gPlayerObj = &obj;
    if (data->speed <= 0.0f) data->speed = 2.5f;
    if (data->stickMax <= 0.0f) data->stickMax = 80.0f;
    if (data->squashImpulse <= 0.0f) data->squashImpulse = 2.0f;
    if (data->stretchStiffness <= 0.0f) data->stretchStiffness = 220.0f;
    if (data->stretchDamping <= 0.0f) data->stretchDamping = 12.0f;
    if (data->motionStretch < 0.0f) data->motionStretch = 0.03f;
    if (data->accel <= 0.0f) data->accel = 4.5f;
    if (data->friction <= 0.0f) data->friction = 2.0f;
    if (data->turnSpeed <= 0.0f) data->turnSpeed = 8.0f;

    data->baseScale = obj.scale;
    data->x_stretch = 1.0f;
    data->y_stretch = 1.0f;
    data->z_stretch = 1.0f;
    data->x_stretch_vel = 0.0f;
    data->y_stretch_vel = 0.0f;
    data->z_stretch_vel = 0.0f;
    data->prevHorizSpeed = 0.0f;
    data->prevVertSpeed = 0.0f;
    data->velX = 0.0f;
    data->velZ = 0.0f;
    data->curYaw = 0.0f;

    if (data->zoomiesBoost <= 0.0f) data->zoomiesBoost = 1.25f;
      if(data->maxZoomiesSpeed <= 0.0f) data->maxZoomiesSpeed = 7.5f;
      if(data->bounceSteerLock < 0.0f) data->bounceSteerLock = 0.18f;
      data->bounceLockTimer = 0.0f;
      data->bounceCooldown = 0.0f;

    if (data->perk == 0)
      data->perk = 1;

    data->attackCooldown = 0.0f;
    data->spillPosX = 0.0f;
    data->spillPosZ = 0.0f;
    data->bounceCombo = 0;
    data->bounceComboTimer = 0.0f;
  }

  void destroy(Object& obj, Data *data)
  {
    // clean-up, this is called when the object gets deleted
    if (gPlayerObj == &obj) gPlayerObj = nullptr; // This is used to clean up some unused pointed ref
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    data->attack = 0;
    if (deltaTime <= 0.0001f) return;

    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if(!cb) return;
    auto &body = cb->getBody();

    if(data->bounceLockTimer > 0.0f) data->bounceLockTimer -= deltaTime;
    if(data->boucneCooldown > 0.0f) data->bounceCooldown -= deltaTime;
    if(data->attackCooldown > 0.0f) data->attackCooldown -= deltaTime;

    if (data->bounceCombo > 0)
    {
      data->bounceComboTimer -= deltaTime;
      if (data->bounceComboTimer <= 0.0f)
      {
        data->bounceCombo = 0;
      }
    }

    auto inp = joypad_get_inputs(JOYPAD_PORT_1);
    float sx = inp.stick_x / data->stickMax;
    float sy = inp.stick_y / data->stickMax;
    float len = std::sqrt(sx * sx + sy * sy);

    auto btns = joypad_get_buttons_pressed(JOYPAD_PORT_1);
    if (btns.a) {
      data->zoomies = !data->zoomies;
      if (!data->zoomies) {
        data->bounceLockTimer, data->bounceCooldown, data->bounceComboTimerz = 0.0f;
        data->bounceCombo = 0;
      }
    }

    if (attackAnimTimer > 0.0f) {
      attackAnimTimer -= deltaTime;
    }

    if (btns.b && data->attackCooldown <= 0.0f) {
      attackAnimTimer = 0.35f;

      switch (data->perk) {
        case 1:
          data->attack = 1;
          data->attackCooldown = 0.45f;
          playAnimFromStart(obj, ANIM_PUNCH);
          break;
        
        case 2:
        {
          data->attack = 2;
          data->attackCooldown = 1.40f;
          playAnimFromStart(obj, ANIM_PUNCH);

          float forwardDist = 2.2f;
          data->spillPosX = obj.pos.x + std::sin(data->curYaw) * forwardDist;
          data->spillPosZ = obj.pos.z + std::cos(data->curYaw) * forwardDist;

          fm_vec3_t spawnPos = {data->spillPosX, obj.pos.y, data->spillPosZ};
          obj.getScene().addObject("prefabs/watertrust"_prefab, spawnPos);
          break;
        }
        case 3:
          data->attack = 3;
          data->attackCooldown = 0.80f;
          data->zoomies = true; 
          data->bounceComboTimer = 2.5f;
          playAnimFromStart(obj, ANIM_JUMP);
          data->velX = std::sin(data->curYaw) * data->maxZoomiesSpeed;
          data->velZ = std::cos(data->curYaw) * data->maxZoomiesSpeed;
          break;
        
        default:
          data->attack = 1;
          data->attackCooldownn = 0.45f;
          playAnimFromStart(obj, ANIM_PUNCH);
          break;
      }
    }
    float targetVx = 0.0f;
    float targetVz = 0.0f;
    //if the stick value is greater than the deadzone, the animation is set to running and the player moves.
    //else, the animation is set to idle.
    if (len > 0.08f) // 0.08f is the deadzone for the stick value.
    {
      if(len > 1.0f) {
        sx /= len;
        sy /= len;
      }
      targetVx = sx * data->speed;
      targetVz = -sy * data->speed;

      if (attackAnimTimer <= 0.0f)
      {
        if (auto *anim = obj.getComponent<P64::Comp::AnimModel>()) {
          if (anim->getMainAnim() == anim->getAnim(ANIM_PUNCH) || anim->getMainAnim() == anim->getAnim(ANIM_JUMP)) {
            t3d_anim_set_time(anim->getMainAnim(), 0.0f);
          }
        }
        setAnim(obj, (len > 0.08f) ? ANIM_RUNNING : ANIM_IDLE);
      }
    } 
    else 
    {
      if (attackAnimTimer <= 0.0f)
      {
        setAnim(obj, ANIM_IDLE);
      }
    }

    if(data->bounceLockTimer <= 0.0f)
    {
      float curSpeed = std::sqrt(data->velX * data->velX + data->velZ * data->velZ);

      if(data->zoomies && curSpeed > data->speed && len > 0.08f)
      {
        float desiredDirX = sx;
        float desiredDirZ = -sy;
        float curDirX = data->velX / curSpeed;
        float curDirZ = data->velZ / curSpeed;

        float steerBlend = data->accel * deltaTime;
        if(steerBlend > 1.0f) steerBlend = 1.0f;

        float newDirX = curDirX + (desiredDirX - curDirX) * steerBlend;
        float newDirZ = curDirZ + (desiredDirZ - curDirZ) * steerBlend;
        float dirLen = std::sqrt(newDirX * newDirX + newDirZ * newDirZ);
        if(dirLen > 0.0001f)
        {
          data->velX = (newDirX / dirLen) * curSpeed;
          data->velZ = (newDirZ / dirLen) * curSpeed;
        }
      }else{
        float postFriction = data->friction;
        if (data->zoomies){
          postFriction = data->friction * 0.4f;
        }
        float rate = (len > 0.08f) ? data->accel : postFriction;
        float blend = rate * deltaTime;
        if(blend > 1.0f) blend = 1.0f;
        data->velX += (targetVx - data->velX) * blend;
        data->velZ += (targetVz - data->velZ) * blend;
      }
    }

    float preVelX = data->velX;
    float preVelZ = data->velZ;
    float preSpeed = std::sqrt(preVelX * preVelX + preVelZ * preVelZ);

    body.inputVelocity = {data->velX, 0.0f, data->velZ};

    fm_vec3_t prevPos = obj.pos;
    body.moveAndSlide(deltaTime);

    float dx = (obj.pos.x - prevPos.x) / deltaTime;
    float dy = (obj.pos.y - prevPos.y) / deltaTime;
    float dz = (obj.pos.z - prevPos.z) / deltaTime;

    bool bounced = false;
    if(data->zoomies && data->bounceCooldown <= 0.0f && preSpeed > 0.5f)
    {
      float blockedX = dx - preVelX;
      float blockedZ = dz - preVelZ;
      float blockedLen = std::sqrt(blockedX * blockedX + blockedZ * blockedZ);

      bool hitWallLike = !body.isOnFloor() || body.isOnSteepSurface() || (blockedLen > preSpeed * 0.35f);
      if(hitWallLike && blockedLen > preSpeed * 0.25f)
      {
        float nx = blockedX / blockedLen;
        float nz = blockedZ / blockedLen;
        float dot = preVelX * nx + preVelZ * nz;

        if(dot < 0.0f)
        {
          float refX = preVelX - 2.0f * dot * nx;
          float refZ = preVelZ - 2.0f * dot * nz;
          float refLen = std::sqrt(refX * refX + refZ * refZ);

          if(refLen > 0.0001f)
          {
            float newSpeed = preSpeed * data->zoomiesBoost;
            if(newSpeed > data->maxZoomiesSpeed) newSpeed = static_cast<float>(data->maxZoomiesSpeed);

            data->velX = (refX / refLen) * newSpeed;
            data->velZ = (refZ / refLen) * newSpeed;
            data->bounceLockTimer = data->bounceSteerLock;
            data->bounceCooldown = 0.08f;
            bounced = true;
            data->bounceCombo++;
            data->bounceComboTimer = 2.5f;
            debugf("Bounce combo: %d\n", data->bounceCombo);
          }
        }
      }
    }

    if(!bounced)
    {
      data->velX = dx;
      data->velZ = dz;
    }

    float velSpeed = std::sqrt(data->velX * data->velX + data->velZ * data->velZ);
    if((bounced || data->bounceLockTimer > 0.0f) && velSpeed > 0.1f)
    {
      float targetYaw = atan2f(data->velX, data->velZ);
      float diff = targetYaw - data->curYaw;
      while(diff > 3.14159265f) diff -= 6.2831853f;
      while(diff < -3.14159265f) diff += 6.2831853f;

      float turnBlend = (bounced ? 1.0f : data->turnSpeed * 2.0f * deltaTime);
      if(turnBlend > 1.0f) turnBlend = 1.0f;
      data->curYaw += diff * turnBlend;
      fm_quat_from_euler_zyx(&obj.rot, 0.0f, data->curYaw, 0.0f);
    }else if(len > 0.08f){
      float targetYaw = atan2f(sx, -sy);
      float diff = targetYaw - data->curYaw;
      while (diff >  3.14159265f) diff -= 6.2831853f;
      while (diff < -3.14159265f) diff += 6.2831853f;

      float turnBlend = data->turnSpeed * deltaTime;
      if(turnBlend > 1.0f) turnBlend = 1.0f;
      data->curYaw += diff * turnBlend;
      fm_quat_from_euler_zyx(&obj.rot, 0.0f, data->curYaw, 0.0f);
    }

    float horizSpeed = std::sqrt(dx * dx + dz * dz);
    float vertSpeed  = std::fabs(dy);

    float dHoriz = horizSpeed - data->prevHorizSpeed;
    float dVert  = vertSpeed  - data->prevVertSpeed;
    data->prevHorizSpeed = horizSpeed;
    data->prevVertSpeed  = vertSpeed;

    float horizKick = dHoriz * data->squashImpulse;
    data->z_stretch_vel += horizKick;
    data->x_stretch_vel -= horizKick * 0.5f;
    data->y_stretch_vel -= horizKick * 0.5f;

    float vertKick = dVert * data->squashImpulse;
    data->y_stretch_vel += vertKick;
    data->x_stretch_vel -= vertKick * 0.5f;
    data->z_stretch_vel -= vertKick * 0.5f;

    float stretchZ = horizSpeed * data->motionStretch;
    float stretchY = vertSpeed  * data->motionStretch;
    if (stretchZ > 0.35f) stretchZ = 0.35f;
    if (stretchY > 0.35f) stretchY = 0.35f;

    float targetZ = 1.0f + stretchZ - stretchY * 0.5f;
    float targetY = 1.0f + stretchY - stretchZ * 0.5f;
    float targetX = 1.0f - (stretchZ + stretchY) * 0.5f;

    // Step the springs (Like lerp, but with bouncy/overshoot effect, not possible with simple lerp function)
    float dt = (deltaTime > 0.05f) ? 0.05f : deltaTime;

    data->x_stretch = springStep(data->x_stretch, targetX, data->x_stretch_vel, data->stretchStiffness, data->stretchDamping, dt);
    data->y_stretch = springStep(data->y_stretch, targetY, data->y_stretch_vel, data->stretchStiffness, data->stretchDamping, dt);
    data->z_stretch = springStep(data->z_stretch, targetZ, data->z_stretch_vel, data->stretchStiffness, data->stretchDamping, dt);

    obj.scale.x = data->baseScale.x * data->x_stretch;
    obj.scale.y = data->baseScale.y * data->y_stretch;
    obj.scale.z = data->baseScale.z * data->z_stretch;

    gPlayerX = obj.pos.x;
    gPlayerZ = obj.pos.z;
    gPlayerYaw = data->curYaw;
    gPlayerAttack = data->attack;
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
