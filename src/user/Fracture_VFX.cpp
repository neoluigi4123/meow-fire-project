#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/model.h"
#include "renderer/material.h"
#include "Fracture_VFX.h"

namespace P64::Script::C5F1061831EDAA51
{
  P64_DATA(
    [[P64::Name("Color")]]
    color_t color = {255, 255, 255, 255};
    [[P64::Name("Duration (s)")]]
    float duration = 0.45f;
    [[P64::Name("Start Scale")]]
    float startScale = 0.4f;
    [[P64::Name("End Scale")]]
    float endScale = 1.6f;
    [[P64::Name("Rise")]]
    float rise = 0.6f;

    fm_vec3_t baseScale;
    float baseY;
    float age;
  );

  void setPrim(Object &obj, color_t c)
  {
    if (auto *model = obj.getComponent<Comp::Model>()) {
      model->getMatInstance().colorPrim = c;
    }
  }

  void applyLife(Object &obj, Data *data, float t)
  {
    // Ease out
    float e = 1.0f - (1.0f - t) * (1.0f - t);

    float s = data->startScale + (data->endScale - data->startScale) * e;
    obj.scale = {data->baseScale.x * s, data->baseScale.y * s, data->baseScale.z * s};
    obj.pos.y = data->baseY + data->rise * e;

    color_t c = data->color;
    c.a = (uint8_t)(data->color.a * (1.0f - t));
    setPrim(obj, c);
  }

  void init(Object& obj, Data *data)
  {
    User::FractureParams params;
    if (User::takeFracturePending(obj.id, data->color, params)) {
      data->duration = params.duration;
      data->startScale = params.startScale;
      data->endScale = params.endScale;
      data->rise = params.rise;
    }
    if (data->duration < 0.01f) data->duration = 0.01f;

    data->baseScale = obj.scale;
    data->baseY = obj.pos.y;
    data->age = 0.0f;
    applyLife(obj, data, 0.0f);
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    data->age += deltaTime;
    float t = data->age / data->duration;
    if (t >= 1.0f) {
      obj.remove();
      return;
    }
    applyLife(obj, data, t);
  }
}
