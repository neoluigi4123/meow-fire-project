#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "WaterSpill.h"
#include <cmath>

namespace P64::Script::CF01D608BAE85986
{
  P64_DATA(
    [[P64::Name("Forward Speed")]]
    float speed = 7.0f;
    [[P64::Name("Up Speed")]]
    float upSpeed = 3.0f;
    [[P64::Name("Gravity")]]
    float gravity = 14.0f;
    [[P64::Name("Start Height")]]
    float startHeight = 0.5f;
    [[P64::Name("Start Scale")]]
    float startScale = 0.6f;
    [[P64::Name("End Scale")]]
    float endScale = 1.4f;
    [[P64::Name("Grow Time (s)")]]
    float growTime = 0.4f;
    [[P64::Name("Hit Radius")]]
    float hitRadius = 0.8f;

    fm_vec3_t vel;
    fm_vec3_t baseScale;
    float age;
    int8_t slot = -1;
  );

  void init(Object& obj, Data *data)
  {
    float yaw = User::gWaterPendingYaw;
    float dirX = std::sin(yaw);
    float dirZ = std::cos(yaw);

    data->vel = {dirX * data->speed, data->upSpeed, dirZ * data->speed};
    data->baseScale = obj.scale;
    data->age = 0.0f;
    fm_quat_from_euler_zyx(&obj.rot, 0.0f, yaw, 0.0f);

    obj.pos.y += data->startHeight;
    obj.scale = {data->baseScale.x * data->startScale, data->baseScale.y * data->startScale, data->baseScale.z * data->startScale};

    data->slot = User::waterShotStart(obj.pos, data->hitRadius, dirX, dirZ);
  }

  void destroy(Object& obj, Data *data)
  {
    User::waterShotEnd(data->slot);
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    data->age += deltaTime;

    data->vel.y -= data->gravity * deltaTime;
    obj.pos.x += data->vel.x * deltaTime;
    obj.pos.y += data->vel.y * deltaTime;
    obj.pos.z += data->vel.z * deltaTime;

    // The ground is always at 0
    bool consumed = data->slot >= 0 && User::gWaterShots[data->slot].consumed;
    if (consumed || obj.pos.y <= 0.0f) {
      User::waterShotEnd(data->slot);
      data->slot = -1;
      obj.remove();
      return;
    }

    float t = data->age / data->growTime;
    if (t > 1.0f) t = 1.0f;
    float s = data->startScale + (data->endScale - data->startScale) * t;
    obj.scale = {data->baseScale.x * s, data->baseScale.y * s, data->baseScale.z * s};

    if (data->slot >= 0) User::gWaterShots[data->slot].pos = obj.pos;
  }
}
