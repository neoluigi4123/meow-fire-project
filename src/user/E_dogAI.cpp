#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "E_AI.h"
#include "E_dogAIData.h"
#include <cmath>

namespace P64::Script::CC5C799850628C1C
{
  P64_DATA_TYPE(User::E_dogAIData);

  static void takeHit(Object &obj, Data *data, const User::PlayerInfo &player)
  {
    float toX = obj.pos.x - player.pos.x;
    float toZ = obj.pos.z - player.pos.z;
    float dist = std::sqrt(toX * toX + toZ * toZ);
    if (dist > data->hitRange) return;

    if (dist >= 0.001f) {
      float dot = (std::sin(player.yaw) * toX + std::cos(player.yaw) * toZ) / dist;
      if (dot < 0.55f) return;
    }

    data->life -= data->damage * gPlayerDamageFactor;
    if (data->life <= 0.0f) {
      gEnemyKills++; // gives the player some zoomies gauge
      obj.remove();
    }
  }

  static void attack0(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
  }

  static void attack1(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    takeHit(obj, data, player);
  }

  static void attack2(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
  }

  static void attack3(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
  }

  void init(Object& obj, Data *data)
  {
    if (data->startLife <= 0.0f) data->startLife = 10.0f;
    if (data->hitRange <= 0.0f) data->hitRange = 3.0f;
    if (data->damage <= 0.0f) data->damage = 1.0f;

    data->life = data->startLife;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    User::runEnemyAI(obj, data, deltaTime, attack0, attack1, attack2, attack3);
  }
}
