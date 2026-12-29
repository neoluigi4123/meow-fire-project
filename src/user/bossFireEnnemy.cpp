#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "bossFireEnnemyData.h"
#include "E_AI.h"
#include "WaterSpill.h"
#include "levelHandlerData.h"
#include "scene/components/animModel.h"
#include <cmath>
#include <cstdlib>

static inline void setAnim(P64::Object &obj, int16_t idx)
{
  if (auto *anim = obj.getComponent<P64::Comp::AnimModel>()) {
    if (anim->getMainAnim() != anim->getAnim(idx)) anim->setMainAnim(idx);
  }
}

namespace P64::Script::CE4FBA0C7F78C62A
{
  P64_DATA_TYPE(User::bossFireEnnemyData);

  constexpr uint8_t MAX_TRACKED_SPAWNED_ENEMIES = 48;
  static uint16_t spawnedEnemyIds[MAX_TRACKED_SPAWNED_ENEMIES] = {};

  constexpr float PUNCH_ANGLE = 0.866f;
  constexpr float WATER_HIT_RADIUS = 1.0f;
  constexpr float WATER_DAMAGE_MULT = 3.0f;

  static void pruneSpawnedEnemies(Object &obj)
  {
    auto &scene = obj.getScene();
    for (uint8_t i = 0; i < MAX_TRACKED_SPAWNED_ENEMIES; ++i)
    {
      uint16_t &enemyId = spawnedEnemyIds[i];
      if (enemyId != 0 && !scene.getObjectById(enemyId))
        enemyId = 0;
    }
  }

  static uint8_t getRoomEnemyCount(Object &obj)
  {
    uint8_t count = 1; // The boss itself is an enemy in the room.
    if (User::gCurrentRoomData)
    {
      const auto *room = User::gCurrentRoomData;
      for (uint8_t i = 0; i < room->enemyCount; ++i)
      {
        if (room->aliveMask & (1u << i))
          ++count;
      }
    }

    auto &scene = obj.getScene();
    for (uint8_t i = 0; i < MAX_TRACKED_SPAWNED_ENEMIES; ++i)
    {
      if (spawnedEnemyIds[i] != 0 && scene.getObjectById(spawnedEnemyIds[i]))
        ++count;
    }
    return count;
  }

  static void clearSpawnedEnemies(Object &obj)
  {
    for (uint8_t i = 0; i < MAX_TRACKED_SPAWNED_ENEMIES; ++i)
    {
      if (Object *enemy = obj.getScene().getObjectById(spawnedEnemyIds[i]))
        enemy->remove();
      spawnedEnemyIds[i] = 0;
    }
  }

  static void clearRoomEnemies(Object &obj)
  {
    auto &scene = obj.getScene();
    if (User::gCurrentRoomData)
    {
      auto *room = User::gCurrentRoomData;
      for (uint8_t i = 0; i < room->enemyCount; ++i)
      {
        if (Object *enemy = scene.getObjectById(room->enemyIds[i]))
          enemy->remove();
        room->enemyIds[i] = 0;
      }

      room->aliveMask = 0;
      if (room->saveIndex >= 0 && room->saveIndex < User::MAX_SAVED_ROOMS)
        User::gSavedRooms[room->saveIndex].aliveMask = 0;
    }

    clearSpawnedEnemies(obj);
  }

  // Removes life (with the player's damage perk). When defeated, clears the room and spawns the perks
  static void applyHit(Object &obj, Data *data, float damageMult)
  {
    data->life -= data->damage * gPlayerDamageFactor * damageMult;
    if (data->life <= 0.0f) {
      User::setFloorBossDefeated(User::gCurrentFloor);
      clearRoomEnemies(obj);
      int8_t attackPerk = -1;
      auto *playerData = gPlayerObj ? gPlayerObj->getScriptData<User::CharacterData>() : nullptr;
      if (playerData && std::rand() % 2) attackPerk = (playerData->currentAttack == 2) ? 4 : 5;
      User::rollFloorPerks(User::gCurrentFloor, 3, attackPerk); // Spawn 3 perks
      gZoomiesGaugeGain += data->zoomiesReward;
      obj.remove();
    }
  }

  // Damages the boss if it is in range and in front of the player
  static void takeHit(Object &obj, Data *data, const User::PlayerInfo &player, float damageMult = 1.0f, float maxRange = -1.0f, bool checkCone = true)
  {
    float range = (maxRange > 0.0f) ? maxRange : data->hitRange;
    float toX = obj.pos.x - player.pos.x;
    float toZ = obj.pos.z - player.pos.z;
    float dist = std::sqrt(toX * toX + toZ * toZ);
    if (dist > range) return;

    if (checkCone && dist >= 0.001f) {
      float dot = (std::sin(player.yaw) * toX + std::cos(player.yaw) * toZ) / dist;
      if (dot < PUNCH_ANGLE) return;
    }

    applyHit(obj, data, damageMult);
  }

  // Player is not attacking
  static void attack0(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
  }

  // Punch
  static void attack1(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    takeHit(obj, data, player);
  }

  // Spill water, the damage comes from the water itself
  static void attack2(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
  }

  // Bounce
  static void attack3(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    takeHit(obj, data, player);
  }

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void init(Object& obj, Data *data)
  {
    // initialization, this is called once when the object spawns
    if (data->minBurstDelay <= 0.0f) data->minBurstDelay = 2.0f;
    if (data->maxBurstDelay < data->minBurstDelay) data->maxBurstDelay = data->minBurstDelay;
    if (data->minBurstCount <= 0) data->minBurstCount = 1;
    if (data->maxBurstCount < data->minBurstCount) data->maxBurstCount = data->minBurstCount;
    if (data->startLife <= 0.0f) data->startLife = 10.0f;
    if (data->hitRange <= 0.0f) data->hitRange = 2.5f;
    if (data->damage <= 0.0f) data->damage = 1.0f;

    data->life = data->startLife;
    data->spawnTimer = 0.0f;
  }

  void destroy(Object& obj, Data *data)
  {
    clearSpawnedEnemies(obj);
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    pruneSpawnedEnemies(obj);

    // this is called once every frame, put your main logic here
    setAnim(obj, 0); // Anim '0' is Idle
    std::rand();

    User::runEnemyAI(obj, data, deltaTime, attack0, attack1, attack2, attack3);
    if (data->life <= 0.0f) return; // just got defeated

    float waterDirX, waterDirZ;
    if (User::waterShotHits(obj, WATER_HIT_RADIUS, waterDirX, waterDirZ, true)) {
      applyHit(obj, data, WATER_DAMAGE_MULT);
      if (data->life <= 0.0f) return;
    }

    if (data->life < data->startLife * 0.5f) {
      data->spawnTimer -= deltaTime;
      if (data->spawnTimer <= 0.0f) {
        float rDelay = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
        data->spawnTimer = data->minBurstDelay + rDelay * (data->maxBurstDelay - data->minBurstDelay);

        int32_t minC = data->minBurstCount;
        int32_t maxC = data->maxBurstCount;
        if (maxC < minC) maxC = minC;
        int32_t count = minC + (std::rand() % (maxC - minC + 1));

        for (int32_t i = 0; i < count; ++i) {
          if (getRoomEnemyCount(obj) > 7)
            break;

          float rx = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
          float rz = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);

          fm_vec3_t spawnPos = {
            obj.pos.x + data->roomMinX + rx * (data->roomMaxX - data->roomMinX),
            obj.pos.y + 1.0f,
            obj.pos.z + data->roomMinZ + rz * (data->roomMaxZ - data->roomMinZ)
          };

          uint16_t enemyId = obj.getScene().addObject("prefabs/smallFire"_prefab, spawnPos);
          for (uint8_t tracked = 0; tracked < MAX_TRACKED_SPAWNED_ENEMIES; ++tracked)
          {
            uint16_t &trackedId = spawnedEnemyIds[tracked];
            if (trackedId == 0)
            {
              trackedId = enemyId;
              break;
            }
          }
        }
      }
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
