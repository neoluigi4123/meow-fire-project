#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/charBody.h"
#include <cmath>


namespace P64::Script::C4E8B9D13A5C0760
{
  P64_DATA(
    [[P64::Name("Speed")]]
    float speed;
    [[P64::Name("Max Stick Value")]]
    float stickMax;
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
  );

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void init(Object& obj, Data *data)
  {
    // initialization, this is called once when the object spawns
    if (data->speed <= 0.0f) {
      data->speed = 2.5f;
    }
    if (data->stickMax <= 0.0f) {
      data->stickMax = 80.0f;
    }
  }

  void destroy(Object& obj, Data *data)
  {
    // clean-up, this is called when the object gets deleted
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    // this is called once every frame, put your main logic here
    float MOVE_SPEED = data->speed;
    float STICK_MAX = data->stickMax;
    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if (!cb) return;

    auto &body = cb->getBody();
    auto inp = joypad_get_inputs(JOYPAD_PORT_1);

    float sx = inp.stick_x / STICK_MAX;
    float sy = inp.stick_y / STICK_MAX;
    float len = std::sqrt(sx * sx + sy * sy);

    if (len > 0.08f) {

    if (len > 1.0f) {
      sx /= len;
      sy /= len;
    }

    body.inputVelocity = {sx * MOVE_SPEED, 0.0f, -sy * MOVE_SPEED};

    fm_vec3_t cur_vel = body.getVelocity();
    obj.scale.x = abs(cur_vel.x) / 15.0f + 1.0f;
    obj.scale.y = abs(cur_vel.y) / 15.0f + 1.0f;

    float yaw = atan2f(sx, -sy);
    fm_quat_from_euler_zyx(&obj.rot, 0.0f, yaw, 0.0f);
    } else {
      body.inputVelocity = {};
    }
    body.moveAndSlide(deltaTime);

        if(inp.btn.z)
    {
      body.debugDraw();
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
