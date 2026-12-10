#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/charBody.h"
#include <cmath>
#include "scene/components/animModel.h"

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
static constexpr int16_t ANIM_PUNCH = 1;
static constexpr int16_t ANIM_IDLE = 2;

static inline void setAnim(P64::Object &obj, int16_t idx)
{
  if (auto *anim = obj.getComponent<P64::Comp::AnimModel>()) {
    if (anim->getMainAnim() != anim->getAnim(idx)) anim->setMainAnim(idx);
  }
}

namespace P64::Script::C4E8B9D13A5C0760
{
  P64_DATA(
    [[P64::Name("Speed")]]
    float speed = 2.5f;
    [[P64::Name("Max Stick Value")]]
    float stickMax = 80.0f;
    [[P64::Name("Impact Impulse")]]
    float squashImpulse = 2.0f;
    [[P64::Name("Spring Stiffness")]]
    float stretchStiffness = 220.0f;
    [[P64::Name("Spring Damping")]]
    float stretchDamping = 12.0f;
    [[P64::Name("Motion Stretch")]]
    float motionStretch = 0.03f;
    [[P64::Name("Acceleration")]]
    float accel = 4.0f;
    [[P64::Name("Friction")]]
    float friction = 2.0f;
    [[P64::Name("Turn Speed")]]
    float turnSpeed = 8.0f;
    [[P64::Name("zoomies boost")]]
    float zoomiesBoost = 1.25f;
    [[P64::Name("max zoomies speed")]]
    float maxZoomiesSpeed = 7.5f;
    [[P64::Name("bounce steer lock")]]
    float bounceSteerLock = 0.18f;

    float bounceLockTimer = 0.0f;
    float bounceCooldown = 0.0f;
    fm_vec3_t baseScale;
    float x_stretch;
    float y_stretch;
    float z_stretch;
    float x_stretch_vel = 0.0f;
    float y_stretch_vel = 0.0f;
    float z_stretch_vel = 0.0f;
    float prevHorizSpeed = 0.0f;
    float prevVertSpeed = 0.0f;
    float velX = 0.0f;
    float velZ = 0.0f;
    float curYaw = 0.0f;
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
    [[P64::Name("zoomies mode")]]
    bool zoomies = false;
  );

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void init(Object& obj, Data *data)
  {
    // initialization, this is called once when the object spawns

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
  }

  void destroy(Object& obj, Data *data)
  {
    // clean-up, this is called when the object gets deleted
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    // this is called once every frame, put your main logic here

    // float MOVE_SPEED = data->speed;
    // float STICK_MAX = data->stickMax;
    // auto *cb = obj.getComponent<P64::Comp::CharBody>();
    // if (!cb) return;

    // auto &body = cb->getBody();
    // auto inp = joypad_get_inputs(JOYPAD_PORT_1);

    // float sx = inp.stick_x / STICK_MAX;
    // float sy = inp.stick_y / STICK_MAX;
    // float len = std::sqrt(sx * sx + sy * sy);

    // float targetVx = 0.0f;
    // float targetVz = 0.0f;

    // if (len > 0.08f) {
    //   if (len > 1.0f) {
    //     sx /= len;
    //     sy /= len;
    //   }

    //   targetVx = sx * MOVE_SPEED;
    //   targetVz = -sy * MOVE_SPEED;

    //   // Smoothly turn into the slide (shortest-angle lerp)
    //   float targetYaw = atan2f(sx, -sy);
    //   float diff = targetYaw - data->curYaw;
    //   while (diff >  3.14159265f) diff -= 6.2831853f;
    //   while (diff < -3.14159265f) diff += 6.2831853f;

    //   float turnBlend = data->turnSpeed * deltaTime;
    //   if (turnBlend > 1.0f) turnBlend = 1.0f;
    //   data->curYaw += diff * turnBlend;

    //   fm_quat_from_euler_zyx(&obj.rot, 0.0f, data->curYaw, 0.0f);
    // }

    // // Use Traction when holding the stick, Slide Friction when released
    // float rate = (len > 0.08f) ? data->accel : data->friction;
    // float blend = rate * deltaTime;
    // if (blend > 1.0f) blend = 1.0f;

    // data->velX += (targetVx - data->velX) * blend;
    // data->velZ += (targetVz - data->velZ) * blend;

    // body.inputVelocity = {data->velX, 0.0f, data->velZ};

    // fm_vec3_t prevPos = obj.pos; // Store objects positions before applying body movements;
    // body.moveAndSlide(deltaTime);

    // if (deltaTime <= 0.0001f) return; // this avoids dividing by 0

    // // this is like using velocity, but since velocity don't resovles/returns a static object, we use the delta directly from obj.pos
    // float dx = (obj.pos.x - prevPos.x) / deltaTime;
    // float dy = (obj.pos.y - prevPos.y) / deltaTime;
    // float dz = (obj.pos.z - prevPos.z) / deltaTime;

    // data->velX = dx;
    // data->velZ = dz;

    if (deltaTime <= 0.0001f) return;

    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if(!cb) return;
    auto &body = cb->getBody();

    if(data->bounceLockTimer > 0.0f) data->bounceLockTimer -= deltaTime;
    if(data->bounceCooldown > 0.0f) data->bounceCooldown -= deltaTime;

    auto inp = joypad_get_inputs(JOYPAD_PORT_1);
    float sx = inp.stick_x / data->stickMax;
    float sy = inp.stick_y / data->stickMax;
    float len = std::sqrt(sx * sx + sy * sy);

    float targetVx = 0.0f;
    float targetVz = 0.0f;

    if (len > 0.08f)
    {
      if(len > 1.0f) {
        sx /= len;
        sy /= len;
      }
      targetVx = sx * data->speed;
      targetVz = -sy * data->speed;
      setAnim(obj, ANIM_RUNNING);
    } else {setAnim(obj, ANIM_IDLE);}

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
