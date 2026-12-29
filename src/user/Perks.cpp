#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "levelHandlerData.h"
#include "E_AI.h"
#include <cmath>

namespace P64::Script::C77270A0E2761580
{
  P64_DATA(
    [[P64::Name(Player)]]
    ObjectRef player;
    [[P64::Name("Perks Type"), P64::Range(0,5)]]
    int perkType = 0;
    [[P64::Name("Hit Range")]]
    float hitRange = 3.0f;
    int8_t floor = -1;
  );

  static void hitPerk(Object &obj, Data *data, const User::PlayerInfo &player, float maxRange = -1.0f, bool checkCone = true)
  {
    float range = (maxRange > 0.0f) ? maxRange : data->hitRange;
    float toX = obj.pos.x - player.pos.x;
    float toZ = obj.pos.z - player.pos.z;
    float dist = std::sqrt(toX * toX + toZ * toZ);
    if (dist > range) return;

    if (checkCone && dist >= 0.001f) {
      float dot = (std::sin(player.yaw) * toX + std::cos(player.yaw) * toZ) / dist;
      if (dot < 0.55f) return;
    }

    Object *playerObj = data->player.get();
    if (!playerObj) playerObj = gPlayerObj;
    if (!playerObj) return;

    auto *playerData = playerObj->getScriptData<User::CharacterData>();
    if (!playerData) return;

    switch (data->perkType)
    {
      case 0: playerData->perkGaugeFillLevel++;   break; // Gauge fill rate
      case 1: playerData->perkSpeedLevel++;       break; // Movement speed
      case 2: playerData->perkAttackDelayLevel++; break; // Attack delay
      case 3: playerData->perkDamageLevel++;      break; // Attack damage
      case 4: playerData->currentAttack = 1;      break; // Normal attack
      case 5: playerData->currentAttack = 2;      break; // Spill water
    }

    if (data->floor >= 0) User::claimFloorPerk((uint8_t)data->floor);

    obj.remove(); // One-hit destroy
  }

  // Not attacking
  static void attack0(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
  }

  // Punch
  static void attack1(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    hitPerk(obj, data, player);
  }

  // Spill water
  static void attack2(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    hitPerk(obj, data, player);
  }

  // Zoomies bounce
  static void attack3(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    hitPerk(obj, data, player, 1.5f, false);
  }

  void init(Object& obj, Data *data)
  {
    User::PendingPerkSpawn cfg;
    if (User::popPerkSpawn(cfg)) {
      data->perkType = cfg.perkType;
      data->floor = cfg.floor;
    }
    if (data->hitRange <= 0.0f) data->hitRange = 3.0f;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (data->floor >= 0 && User::isFloorPerkClaimed((uint8_t)data->floor)) {
      obj.remove();
      return;
    }

    User::runEnemyAI(obj, data, deltaTime, attack0, attack1, attack2, attack3);
  }
}