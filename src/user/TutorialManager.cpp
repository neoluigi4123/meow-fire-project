#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "CharacterData.h"
#include "Fade.h"
#include <cmath>

namespace P64::Script::CDF7B7492D440C52
{
  constexpr float ROOM_SIZE = 10.0f;
  constexpr uint8_t ROOM_COUNT = 5;
  constexpr uint8_t MAX_ENEMIES_PER_ROOM = 4;
  constexpr uint8_t LAST_ROOM = ROOM_COUNT - 1;
  constexpr float STAIRS_TRIGGER_HEIGHT = 1.5f;

  enum EnemyType : uint8_t
  {
    ENEMY_SMALL_FIRE,
    ENEMY_CAT_NORMAL,
    ENEMY_DOG_NORMAL,
    ENEMY_CAT_HARD,
    ENEMY_DOG_HARD
  };

  constexpr uint8_t ROOM_ENEMY_COUNTS[ROOM_COUNT] = { 0, 2, 3, 4, 0 };
  constexpr EnemyType ROOM_ENEMIES[ROOM_COUNT][MAX_ENEMIES_PER_ROOM] = {
    {},
    { ENEMY_CAT_NORMAL, ENEMY_DOG_NORMAL },
    { ENEMY_SMALL_FIRE, ENEMY_SMALL_FIRE, ENEMY_SMALL_FIRE },
    { ENEMY_CAT_NORMAL, ENEMY_CAT_HARD, ENEMY_DOG_NORMAL, ENEMY_DOG_HARD },
    {}
  };

  constexpr float ENEMY_OFFSETS_X[ROOM_COUNT][MAX_ENEMIES_PER_ROOM] = {
    {},
    { -2.0f, 2.0f },
    { -2.0f, 0.0f, 2.0f },
    { -2.0f, 2.0f, -2.0f, 2.0f },
    {}
  };
  constexpr float ENEMY_OFFSETS_Z[ROOM_COUNT][MAX_ENEMIES_PER_ROOM] = {
    {},
    { 0.0f, 0.0f },
    { -2.0f, 0.0f, 2.0f },
    { -2.0f, -2.0f, 2.0f, 2.0f },
    {}
  };

  P64_DATA(
    int8_t activeRoom = -1;
    uint8_t aliveMask[ROOM_COUNT] = {};
    uint16_t enemyIds[ROOM_COUNT][MAX_ENEMIES_PER_ROOM] = {};
    uint16_t doorId;
    uint16_t stairsId = 0;
    bool transitionStarted = false;
  );

  static uint32_t enemyPrefab(EnemyType type, fm_vec3_t &scale, float &yOffset)
  {
    scale = { 1.0f, 1.0f, 1.0f };
    yOffset = 0.0f;

    switch (type)
    {
      case ENEMY_SMALL_FIRE:
        yOffset = 1.0f;
        return "prefabs/smallFire"_prefab;
      case ENEMY_CAT_NORMAL:
        scale = { 0.4f, 0.4f, 0.4f };
        return "prefabs/E_cat"_prefab;
      case ENEMY_DOG_NORMAL:
        scale = { 0.5f, 0.5f, 0.5f };
        yOffset = 1.0f;
        return "prefabs/E_dog"_prefab;
      case ENEMY_CAT_HARD:
        scale = { 0.5f, 0.5f, 0.5f };
        return "prefabs/E_cat_2"_prefab;
      case ENEMY_DOG_HARD:
        scale = { 0.7f, 0.7f, 0.7f };
        return "prefabs/E_dog_2"_prefab;
    }

    return 0;
  }

  static void syncRoomEnemies(Object &obj, Data *data, uint8_t room, bool despawn)
  {
    auto &scene = obj.getScene();
    for (uint8_t i = 0; i < ROOM_ENEMY_COUNTS[room]; i++)
    {
      uint16_t &id = data->enemyIds[room][i];
      if (id == 0) continue;

      Object *enemy = scene.getObjectById(id);
      if (!enemy)
      {
        data->aliveMask[room] &= (uint8_t)~(1u << i);
        id = 0;
      }
      else if (despawn)
      {
        scene.removeObject(*enemy);
        id = 0;
      }
    }
  }

  static void spawnRoomEnemies(Object &obj, Data *data, uint8_t room)
  {
    auto &scene = obj.getScene();
    const float roomX = obj.pos.x + room * ROOM_SIZE;

    for (uint8_t i = 0; i < ROOM_ENEMY_COUNTS[room]; i++)
    {
      if (!(data->aliveMask[room] & (1u << i))) continue;
      if (data->enemyIds[room][i] != 0) continue;

      fm_vec3_t scale;
      float yOffset;
      uint32_t prefab = enemyPrefab(ROOM_ENEMIES[room][i], scale, yOffset);
      if (prefab == 0) continue;

      const fm_vec3_t pos = {
        roomX + ENEMY_OFFSETS_X[room][i],
        obj.pos.y + yOffset,
        obj.pos.z + ENEMY_OFFSETS_Z[room][i]
      };
      data->enemyIds[room][i] = scene.addObject(prefab, pos, scale, { 0.0f, 0.0f, 0.0f, 1.0f });
    }
  }

  static void despawnAllEnemies(Object &obj, Data *data)
  {
    for (uint8_t room = 0; room < ROOM_COUNT; room++)
      syncRoomEnemies(obj, data, room, true);
  }

  static void despawnDoors(Object &obj, Data *data)
  {
    auto &scene = obj.getScene();
    if (data->doorId != 0)
    {
      if (Object *door = scene.getObjectById(data->doorId))
        scene.removeObject(*door);
      data->doorId = 0;
    }
  }

  static void spawnDoors(Object &obj, Data *data, uint8_t room)
  {
    if (ROOM_ENEMY_COUNTS[room] == 0 || data->aliveMask[room] == 0) return;

    auto &scene = obj.getScene();
    const uint32_t prefab = "prefabs/Door"_prefab;
    if (prefab == 0) return;

    const float roomX = obj.pos.x + room * ROOM_SIZE;
    if (data->doorId != 0 && scene.getObjectById(data->doorId))
      return;

    const fm_vec3_t scale{ 1.0f, 1.0f, 1.0f };
    const fm_quat_t rotation{ 0.0f, 0.0f, 0.0f, 1.0f };
    const float exitX = roomX + ROOM_SIZE * 0.5f;
    data->doorId = scene.addObject(
      prefab, { exitX, obj.pos.y, obj.pos.z }, scale, rotation);
  }

  void init(Object &obj, Data *data)
  {
    data->activeRoom = -1;
    data->transitionStarted = false;

    for (uint8_t room = 0; room < ROOM_COUNT; room++)
    {
      data->aliveMask[room] = ROOM_ENEMY_COUNTS[room] == 0
        ? 0
        : (uint8_t)((1u << ROOM_ENEMY_COUNTS[room]) - 1u);
      for (uint8_t i = 0; i < MAX_ENEMIES_PER_ROOM; i++)
        data->enemyIds[room][i] = 0;
    }
    data->doorId = 0;

    data->stairsId = obj.getScene().addObject(
      "prefabs/Stairs"_prefab,
      { obj.pos.x + LAST_ROOM * ROOM_SIZE, obj.pos.y, obj.pos.z },
      { 1.0f, 1.0f, 1.0f },
      { 0.0f, 0.7f, 0.0f, 0.7f });
  }

  void destroy(Object &obj, Data *data)
  {
    despawnAllEnemies(obj, data);
    despawnDoors(obj, data);
    if (data->stairsId != 0)
    {
      if (Object *stairs = obj.getScene().getObjectById(data->stairsId))
        obj.getScene().removeObject(*stairs);
      data->stairsId = 0;
    }
  }

  void update(Object &obj, Data *data, float deltaTime)
  {
    if (data->transitionStarted) return;

    Object *player = gPlayerObj;
    if (!player) return;

    auto *playerData = player->getScriptData<User::CharacterData>();
    if (!playerData) return;

    if (playerData->life <= 0)
    {
      data->transitionStarted = true;
      gPlayerMovable = false;
      User::Fade::toScene(2, 0.5f, 0.5f);
      return;
    }

    const int room = (int)std::floor((player->pos.x - obj.pos.x) / ROOM_SIZE + 0.5f);
    const int nextRoom = room >= 0 && room < ROOM_COUNT ? room : -1;
    if (nextRoom != data->activeRoom)
    {
      if (data->activeRoom >= 0)
      {
        despawnDoors(obj, data);
        syncRoomEnemies(obj, data, (uint8_t)data->activeRoom, true);
      }

      data->activeRoom = (int8_t)nextRoom;
      if (nextRoom >= 0)
      {
        spawnRoomEnemies(obj, data, (uint8_t)nextRoom);
        spawnDoors(obj, data, (uint8_t)nextRoom);
      }
    }
    else if (nextRoom >= 0)
    {
      syncRoomEnemies(obj, data, (uint8_t)nextRoom, false);
      spawnRoomEnemies(obj, data, (uint8_t)nextRoom);
      if (data->aliveMask[nextRoom] == 0)
        despawnDoors(obj, data);
      else
        spawnDoors(obj, data, (uint8_t)nextRoom);
    }

    if (nextRoom == LAST_ROOM && player->pos.y - obj.pos.y >= STAIRS_TRIGGER_HEIGHT)
    {
      data->transitionStarted = true;
      gPlayerMovable = false;
      User::Fade::toScene(1, 0.25f, 0.25f);
    }
  }
}
