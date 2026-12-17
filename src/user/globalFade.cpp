#include "script/globalScript.h"
#include "script/userScript.h"
#include "scene/sceneManager.h"
#include <vi/swapChain.h>
#include "Fade.h"

namespace P64::GlobalScript::E85573AEFABBB425
{
  void onScenePostLoad()
  {
    // fades back in after a Fade::toScene() / Fade::reloadScene()
    User::Fade::onSceneLoaded();
  }

  void onSceneUpdate()
  {
    User::Fade::update(VI::SwapChain::getDeltaTime());
  }

  void onSceneDraw2D()
  {
    User::Fade::draw();
  }
}
