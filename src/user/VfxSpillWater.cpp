#include "script/userScript.h"
#include "scene/sceneManager.h"

namespace P64::Script::CF01D608BAE85986
{
  P64_DATA(
    [[P64::Name("Duration (s)")]]
    float lifeTimer = 0.4f;
  );

  void update(Object& obj, Data *data, float deltaTime)
  {
    data->lifeTimer -= deltaTime;
    if (data->lifeTimer <= 0.0f) {
      obj.remove();
    }
  }
}