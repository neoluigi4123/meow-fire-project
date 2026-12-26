#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "bossFireEnnemyData.h"
#include "CharacterData.h"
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
    auto &scene = obj.getScene();
    for (uint8_t i = 0; i < MAX_TRACKED_SPAWNED_ENEMIES; ++i)
    {
      if (Object *enemy = scene.getObjectById(spawnedEnemyIds[i]))
        scene.removeObject(*enemy);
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
          scene.removeObject(*enemy);
        room->enemyIds[i] = 0;
      }

      room->aliveMask = 0;
      if (room->saveIndex >= 0 && room->saveIndex < User::MAX_SAVED_ROOMS)
        User::gSavedRooms[room->saveIndex].aliveMask = 0;
    }

    clearSpawnedEnemies(obj);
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

    Object* playerObj = data->player.get();
    if (!playerObj) playerObj = gPlayerObj; // ObjectRef can't target the scene's player from a prefab
    if (!playerObj) return;

    auto* playerData = playerObj->getScriptData<User::CharacterData>();
    if (!playerData) return;

    int attack = playerData->attack;
    if (attack == 1) {
    float toX = obj.pos.x - gPlayerX;
    float toZ = obj.pos.z - gPlayerZ;
    float dist = std::sqrt(toX * toX + toZ * toZ);

    if (dist <= data->hitRange) {
      bool facing = (dist < 0.001f);
      if (!facing) {
        float fwdX = std::sin(gPlayerYaw);
        float fwdZ = std::cos(gPlayerYaw);
        float dot = fwdX * (toX / dist) + fwdZ * (toZ / dist);
        if (dot >= 0.866f) {
          facing = true;
          }
        }

        if (facing) {
          data->life -= data->damage * gPlayerDamageFactor;
          if (data->life <= 0.0f) {
            User::setFloorBossDefeated(User::gCurrentFloor);
            clearRoomEnemies(obj);
            User::rollFloorPerks(User::gCurrentFloor, 3); // Spawn 3 perks
            gZoomiesGaugeGain += data->zoomiesReward;
            obj.remove();
            return;
          }
        }
      }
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
