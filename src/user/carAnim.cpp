#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/animModel.h"

namespace P64::Script::C3E239D061262D29
{
  P64_DATA(
  );

  static void playCarAnimation(Object &obj)
  {
    for (uint8_t componentIndex = 0; componentIndex < obj.compCount; ++componentIndex)
    {
      auto *animModel = obj.getComponent<P64::Comp::AnimModel>(componentIndex);
      if (!animModel) continue;

      animModel->setMainAnim(1);
      if (auto *mainAnim = animModel->getMainAnim())
      {
        t3d_anim_set_playing(mainAnim, true);
        t3d_anim_update(mainAnim, 0.0f);
      }
    }
  }

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void init(Object& obj, Data *data)
  {
    playCarAnimation(obj);
  }

  void destroy(Object& obj, Data *data)
  {
    // clean-up, this is called when the object gets deleted
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    // this is called once every frame, put your main logic here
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
