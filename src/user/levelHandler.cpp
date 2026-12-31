#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "levelHandlerData.h"
#include "CharacterData.h"
#include <cmath>
#include <cstdlib>

namespace P64::Script::CAE1FE30BF923578
{
  P64_DATA_TYPE(User::levelHandlerData);

  enum EnemyType : uint8_t
  {
    ENEMY_SMALL_FIRE = 0,
    ENEMY_CAT_NORMAL = 1,
    ENEMY_DOG_NORMAL = 2,
    ENEMY_CAT_HARD = 3,
    ENEMY_DOG_HARD = 4,
    ENEMY_COUNT //let this at the end of the EnemyType list, it's there to count all different ennemy types
  };

  enum PropType : uint8_t
  {
    PROP_TABLE = 0,
    PROP_TV = 1,
    PROP_FRIDGE = 2,
    PROP_COUNT //let this at the end of the PropType list, it's there to count all different prop types
  };

  constexpr uint8_t MAX_PENDING_ENEMY_REMOVALS = 48;
  static uint16_t gPendingEnemyRemovals[MAX_PENDING_ENEMY_REMOVALS];
  static uint8_t gPendingEnemyRemovalCount = 0;

  static void queuePendingEnemyRemoval(uint16_t id)
  {
    if (id == 0) return;

    for (uint8_t i = 0; i < gPendingEnemyRemovalCount; i++)
    {
      if (gPendingEnemyRemovals[i] == id) return;
    }

    if (gPendingEnemyRemovalCount < MAX_PENDING_ENEMY_REMOVALS)
      gPendingEnemyRemovals[gPendingEnemyRemovalCount++] = id;
  }

  static void flushPendingEnemyRemovals(Object &obj)
  {
    if (gPendingEnemyRemovalCount == 0) return;

    auto &scene = obj.getScene();
    for (uint8_t i = 0; i < gPendingEnemyRemovalCount; i++)
    {
      if (Object *enemy = scene.getObjectById(gPendingEnemyRemovals[i]))
        enemy->remove();
    }
    gPendingEnemyRemovalCount = 0;
  }

  static bool isPlayerInRoom(const Object &obj, const Data *data)
  {
    int dx = (int)std::floor((gPlayerX - obj.pos.x) / data->roomSize + 0.5f);
    int dz = (int)std::floor((gPlayerZ - obj.pos.z) / data->roomSize + 0.5f);
    return dx == 0 && dz == 0;
  }

  static float randRange(float minVal, float maxVal)
  {
    return minVal + ((float)rand() / (float)RAND_MAX) * (maxVal - minVal);
  }

  static void saveAliveMask(const Data *data)
  {
    if (data->saveIndex >= 0 && data->saveIndex < User::MAX_SAVED_ROOMS)
      User::gSavedRooms[data->saveIndex].aliveMask = data->aliveMask;
  }

  static uint8_t countAliveEnemies(const Data *data)
  {
    uint8_t alive = 0;
    for (uint8_t i = 0; i < data->enemyCount; i++)
    {
      if (data->aliveMask & (1u << i))
        alive++;
    }
    return alive;
  }

  static void spawnDoors(Object &obj, Data *data)
  {
    if (data->doorsSpawned) return;

    uint8_t floor = User::gCurrentFloor;
    int16_t cellX = (int16_t)std::floor(obj.pos.x / data->roomSize + 0.5f);
    int16_t cellZ = (int16_t)std::floor(obj.pos.z / data->roomSize + 0.5f);
    uint8_t doorMask = User::getRoomDoorMask(floor, cellX, cellZ);
    if (doorMask == 0) return;

    uint32_t doorPrefab = "prefabs/Door"_prefab;
    if (doorPrefab == 0) return;

    auto &scene = obj.getScene();
    float halfRoom = data->roomSize * 0.5f;

    struct DoorDir
    {
      int8_t dx;
      int8_t dz;
      fm_quat_t rot;
    };

    const DoorDir dirs[4] = {
      {  0,  1, {0.0f,  0.70710678f, 0.0f, 0.70710678f} },
      {  1,  0, {0.0f,  0.0f,        0.0f, 1.0f} },
      {  0, -1, {0.0f, -0.70710678f, 0.0f, 0.70710678f} },
      { -1,  0, {0.0f,  1.0f,        0.0f, 0.0f} }
    };

    const fm_vec3_t scale{1.0f, 1.0f, 1.0f};
    const float yOffset = 0.0f;

    for (uint8_t d = 0; d < 4; d++)
    {
      data->doorIds[d] = 0;
      if (!(doorMask & (1u << d))) continue;

      fm_vec3_t pos = {
        obj.pos.x + (float)dirs[d].dx * halfRoom,
        obj.pos.y + yOffset,
        obj.pos.z + (float)dirs[d].dz * halfRoom
      };

      data->doorIds[d] = scene.addObject(doorPrefab, pos, scale, dirs[d].rot);
    }

    data->doorsSpawned = true;
  }

  static void despawnDoors(Object &obj, Data *data, bool fromDestroy = false)
  {
    if (!data->doorsSpawned) return;

    auto &scene = obj.getScene();
    for (uint8_t d = 0; d < 4; d++)
    {
      if (data->doorIds[d] != 0)
      {
        if (fromDestroy)
        {
          queuePendingEnemyRemoval(data->doorIds[d]);
        }
        else if (Object *door = scene.getObjectById(data->doorIds[d]))
        {
          scene.removeObject(*door);
        }
        data->doorIds[d] = 0;
      }
    }

    data->doorsSpawned = false;
  }

  static uint8_t pickWeightedPropType(const Data *data)
  {
    float weights[PROP_COUNT] = {
      data->weightTable > 0.0f ? data->weightTable : 0.0f,
      data->weightTV > 0.0f ? data->weightTV : 0.0f,
      data->weightFridge > 0.0f ? data->weightFridge : 0.0f
    };

    float totalWeight = 0.0f;
    for (uint8_t i = 0; i < PROP_COUNT; i++)
      totalWeight += weights[i];

    if (totalWeight <= 0.0f)
      return (uint8_t)(rand() % PROP_COUNT);

    float roll = randRange(0.0f, totalWeight);
    float cumulative = 0.0f;

    for (uint8_t i = 0; i < PROP_COUNT; i++)
    {
      if (weights[i] <= 0.0f) continue;
      cumulative += weights[i];
      if (roll <= cumulative)
        return i;
    }

    for (uint8_t i = PROP_COUNT; i > 0; i--)
    {
      if (weights[i - 1] > 0.0f)
        return i - 1;
    }

    return 0;
  }

  constexpr float PROP_RADIUS[PROP_COUNT] = {
    1.0f, // PROP_TABLE
    1.0f, // PROP_TV
    1.1f, // PROP_FRIDGE
  };

  constexpr float WALL_THICKNESS = 1.0f;
  constexpr float SPAWN_GAP = 0.1f;
  constexpr float CENTER_CLEARANCE = 0.8f;
  constexpr float ENEMY_HALF_SIZE = 0.6f;
  constexpr int SPAWN_ATTEMPTS = 32;
  constexpr float TABLE_TOP_Y = 1.02f;
  constexpr float PROP_FELL_Y = -0.25f;

  struct Footprint
  {
    float x, z;
    float halfX, halfZ;
  };

  static Footprint getFootprint(const fm_quat_t &rot, const fm_vec3_t &half, const fm_vec3_t &center)
  {
    const fm_vec3_t c = rot * center;
    const fm_vec3_t ax = rot * fm_vec3_t{half.x, 0.0f, 0.0f};
    const fm_vec3_t ay = rot * fm_vec3_t{0.0f, half.y, 0.0f};
    const fm_vec3_t az = rot * fm_vec3_t{0.0f, 0.0f, half.z};
    return {
      c.x, c.z,
      fabsf(ax.x) + fabsf(ay.x) + fabsf(az.x),
      fabsf(ax.z) + fabsf(ay.z) + fabsf(az.z)
    };
  }

  static Footprint getPropFootprint(const User::PropState &prop)
  {
    const float radius = PROP_RADIUS[prop.type];
    return { prop.offset.x, prop.offset.z, radius, radius };
  }

  static float getSeparation(const Footprint &a, const Footprint &b)
  {
    float sepX = fabsf(a.x - b.x) - a.halfX - b.halfX;
    float sepZ = fabsf(a.z - b.z) - a.halfZ - b.halfZ;
    return sepX > sepZ ? sepX : sepZ;
  }

  constexpr Footprint CENTER_AREA = {0.0f, 0.0f, CENTER_CLEARANCE, CENTER_CLEARANCE};

  struct OccupiedAreas
  {
    Footprint areas[4 + User::MAX_ROOM_PROPS + User::MAX_ROOM_ENEMIES];
    uint8_t count = 0;

    void add(const Footprint &fp) { areas[count++] = fp; }

    float separation(const Footprint &fp) const
    {
      float best = 1000.0f;
      for (uint8_t i = 0; i < count; i++)
      {
        float sep = getSeparation(fp, areas[i]);
        if (sep < best) best = sep;
      }
      return best;
    }
  };

  // Stairs and boss
  static void addRoomAreas(const Object &obj, const Data *data, OccupiedAreas &occupied)
  {
    int16_t cellX = (int16_t)std::floor(obj.pos.x / data->roomSize + 0.5f);
    int16_t cellZ = (int16_t)std::floor(obj.pos.z / data->roomSize + 0.5f);
    uint8_t features = User::getRoomFeatures(User::gCurrentFloor, cellX, cellZ);

    // Measured on the meshes, before the room's own rotation
    if (features & User::ROOM_HAS_STAIRS_DOWN)
      occupied.add(getFootprint(obj.rot, {1.6f, 0.0f, 1.05f}, {1.6f, 0.0f, 2.95f}));
    if (features & User::ROOM_HAS_STAIRS_UP) // the Stairs prefab is turned 180 degrees from the room
      occupied.add(getFootprint(obj.rot, {1.45f, 0.0f, 0.95f}, {-1.6f, 0.0f, -2.9f}));
    if (features & User::ROOM_HAS_BOSS)
      occupied.add(getFootprint(obj.rot, {2.23f, 0.0f, 1.21f}, {1.5f, 0.0f, -2.23f}));
  }

  static bool findSpawnSpot(const Data *data, const OccupiedAreas &occupied, const Footprint &fp, float &outX, float &outZ)
  {
    float halfSpread = data->roomSize * 0.5f - data->spawnMargin;
    float inside = data->roomSize * 0.5f - WALL_THICKNESS;
    float limitX = fminf(halfSpread, inside - fp.halfX - fabsf(fp.x));
    float limitZ = fminf(halfSpread, inside - fp.halfZ - fabsf(fp.z));
    if (limitX < 0.0f) limitX = 0.0f;
    if (limitZ < 0.0f) limitZ = 0.0f;

    float best = -1000.0f;
    for (int attempt = 0; attempt < SPAWN_ATTEMPTS; attempt++)
    {
      float x = randRange(-limitX, limitX);
      float z = randRange(-limitZ, limitZ);
      float sep = occupied.separation({fp.x + x, fp.z + z, fp.halfX, fp.halfZ});
      if (sep > best)
      {
        best = sep;
        outX = x;
        outZ = z;
      }
      if (best >= SPAWN_GAP) return true;
    }
    return false;
  }

  // Fills the prop list of a new room. Props that don't fit are left out.
  static void generateProps(const Object &obj, Data *data)
  {
    const fm_quat_t rots[4] = {
      {0.0f,  0.0f,        0.0f, 1.0f},
      {0.0f,  0.70710678f, 0.0f, 0.70710678f},
      {0.0f,  1.0f,        0.0f, 0.0f},
      {0.0f, -0.70710678f, 0.0f, 0.70710678f}
    };

    uint8_t range = data->maxProps - data->minProps;
    uint8_t wanted = data->minProps + (range > 0 ? (uint8_t)(rand() % (range + 1)) : 0);

    OccupiedAreas occupied;
    occupied.add(CENTER_AREA);
    addRoomAreas(obj, data, occupied);

    // Tables go first so that the TVs can be put on them
    uint8_t types[User::MAX_ROOM_PROPS];
    uint8_t tableCount = 0;
    for (uint8_t i = 0; i < wanted; i++)
    {
      types[i] = pickWeightedPropType(data);
      if (types[i] == PROP_TABLE)
      {
        types[i] = types[tableCount];
        types[tableCount++] = PROP_TABLE;
      }
    }

    data->propCount = 0;
    uint8_t nextTable = 0;
    for (uint8_t i = 0; i < wanted; i++)
    {
      User::PropState prop{};
      prop.type = types[i];
      prop.rot = rots[rand() % 4];

      bool tableFree = nextTable < data->propCount && data->props[nextTable].type == PROP_TABLE;
      if (prop.type == PROP_TV && tableFree && randRange(0.0f, 1.0f) < data->tvOnTableChance)
      {
        prop.offset = data->props[nextTable++].offset;
        prop.offset.y += TABLE_TOP_Y;
        data->props[data->propCount++] = prop;
        continue;
      }

      if (!findSpawnSpot(data, occupied, getPropFootprint(prop), prop.offset.x, prop.offset.z))
        continue;

      occupied.add(getPropFootprint(prop));
      data->props[data->propCount++] = prop;
    }
    data->propAliveMask = (uint8_t)((1u << data->propCount) - 1u);
  }

  static void saveProps(const Data *data)
  {
    if (data->saveIndex < 0 || data->saveIndex >= User::MAX_SAVED_ROOMS) return;

    auto &slot = User::gSavedRooms[data->saveIndex];
    slot.propCount = data->propCount;
    slot.propAliveMask = data->propAliveMask;
    for (uint8_t i = 0; i < data->propCount; i++)
      slot.props[i] = data->props[i];
  }

  // Remembers which props are broken and where the others were pushed
  static void syncProps(Object &obj, Data *data)
  {
    if (!data->propsSpawned || data->propCount == 0) return;

    auto &scene = obj.getScene();
    for (uint8_t i = 0; i < data->propCount; i++)
    {
      if (data->propIds[i] == 0) continue;

      Object *prop = scene.getObjectById(data->propIds[i]);
      if (!prop || (prop->flags & ObjectFlags::PENDING_REMOVE))
      {
        data->propAliveMask &= ~(1u << i);
        data->propIds[i] = 0;
        continue;
      }

      data->props[i].offset = prop->pos - obj.pos;
      data->props[i].rot = prop->rot;
    }

    saveProps(data);
  }

  static void spawnProps(Object &obj, Data *data)
  {
    if (data->propsSpawned) return;

    auto &scene = obj.getScene();
    const float inside = data->roomSize * 0.5f - WALL_THICKNESS;

    for (uint8_t i = 0; i < data->propCount; i++)
    {
      data->propIds[i] = 0;
      if (!(data->propAliveMask & (1u << i))) continue;

      auto &prop = data->props[i];
      if (prop.offset.y < PROP_FELL_Y)
      {
        data->propAliveMask &= ~(1u << i);
        continue;
      }

      const float limit = inside - PROP_RADIUS[prop.type];
      if (fabsf(prop.offset.x) > inside) prop.offset.x = prop.offset.x > 0.0f ? limit : -limit;
      if (fabsf(prop.offset.z) > inside) prop.offset.z = prop.offset.z > 0.0f ? limit : -limit;

      uint32_t prefab = 0;
      if (prop.type == PROP_TABLE) prefab = "prefabs/SM_Table"_prefab;
      else if (prop.type == PROP_TV) prefab = "prefabs/SM_TV"_prefab;
      else if (prop.type == PROP_FRIDGE) prefab = "prefabs/SM_Fridge"_prefab;
      if (prefab == 0) continue;

      data->propIds[i] = scene.addObject(prefab, obj.pos + prop.offset, {1.0f, 1.0f, 1.0f}, prop.rot);
    }

    data->propsSpawned = true;
  }

  static void despawnProps(Object &obj, Data *data, bool fromDestroy = false)
  {
    if (!data->propsSpawned) return;

    // When destroyed, the scene itself may be going away: keep the state of the last update
    if (!fromDestroy) syncProps(obj, data);

    auto &scene = obj.getScene();
    for (uint8_t i = 0; i < data->propCount; i++)
    {
      if (data->propIds[i] != 0)
      {
        if (fromDestroy)
        {
          queuePendingEnemyRemoval(data->propIds[i]);
        }
        else if (Object *prop = scene.getObjectById(data->propIds[i]))
        {
          prop->remove();
        }
        data->propIds[i] = 0;
      }
    }

    data->propsSpawned = false;
  }

  static void despawnHeal(Object &obj, Data *data, bool fromDestroy = false)
  {
    if (data->healObjectId == 0) return;

    auto &scene = obj.getScene();
    if (fromDestroy)
    {
      queuePendingEnemyRemoval(data->healObjectId);
    }
    else if (Object *heal = scene.getObjectById(data->healObjectId))
    {
      scene.removeObject(*heal);
    }
    data->healObjectId = 0;
  }


  static void updateHeal(Object &obj, Data *data)
  {
    if (data->saveIndex < 0 || data->saveIndex >= User::MAX_SAVED_ROOMS)
      return;

    auto &roomState = User::gSavedRooms[data->saveIndex];
    if (!roomState.used || !roomState.healAvailable)
    {
      data->healObjectId = 0;
      return;
    }

    auto &scene = obj.getScene();
    if (data->healObjectId != 0 && scene.getObjectById(data->healObjectId))
      return;

    data->healObjectId = 0;
    const uint32_t prefab = (rand() % 2 == 0)
      ? "prefabs/CatFood"_prefab
      : "prefabs/Fish"_prefab;
    const fm_vec3_t pos{obj.pos.x, obj.pos.y + 0.5f, obj.pos.z};
    data->healObjectId = scene.addObject(prefab, pos);
  }

  static void syncDeadEnemies(Object &obj, Data *data)
  {
    auto &scene = obj.getScene();
    bool changed = false;

    for (uint8_t i = 0; i < data->enemyCount; i++)
    {
      if (data->enemyIds[i] != 0 && scene.getObjectById(data->enemyIds[i]) == nullptr)
      {
        data->aliveMask &= ~(1u << i);
        data->enemyIds[i] = 0;
        changed = true;
      }
    }

    if (changed) saveAliveMask(data);
  }

  static void spawnEnemies(Object &obj, Data *data)
  {
    auto &scene = obj.getScene();

    OccupiedAreas solid; // what an enemy would get stuck in
    addRoomAreas(obj, data, solid);
    for (uint8_t i = 0; i < data->propCount; i++)
    {
      if (data->propAliveMask & (1u << i))
        solid.add(getPropFootprint(data->props[i]));
    }

    OccupiedAreas occupied = solid;
    occupied.add(CENTER_AREA);

    for (uint8_t i = 0; i < data->enemyCount; i++) //determines which ennemy to spawn, (set the scale and offset manually for each ennemy)
    {
      data->enemyIds[i] = 0;
      if (!(data->aliveMask & (1u << i))) continue;

      uint32_t prefab = 0; // Spawns ennemies prefabs
      fm_vec3_t scale{
        1,
        1,
        1
      };
      float offset = 0.0f;
      if (data->enemyTypes[i] == ENEMY_SMALL_FIRE) {
      prefab = "prefabs/smallFire"_prefab;
      scale = {
        1,
        1,
        1
      };
      offset = 1.0f;
      }
      if (data->enemyTypes[i] == ENEMY_CAT_NORMAL) {
      prefab = "prefabs/E_cat"_prefab;
      scale = {
        0.4,
        0.4,
        0.4
      };
      offset = 0.0f;
      }
     if (data->enemyTypes[i] == ENEMY_DOG_NORMAL){
      prefab = "prefabs/E_dog"_prefab;
      scale = {
        0.5,
        0.5,
        0.5
      };
      offset = 1.0f;
     }
     if (data->enemyTypes[i] == ENEMY_CAT_HARD){
      prefab = "prefabs/E_cat_2"_prefab;
      scale = {
        0.5,
        0.5,
        0.5
      };
      offset = 0.0f;
     }
     if (data->enemyTypes[i] == ENEMY_DOG_HARD){
       prefab = "prefabs/E_dog_2"_prefab;
       scale = {
        0.7,
        0.7,
        0.7
      };
      offset = 0.0f;
     }

      if (prefab == 0) continue;

      const Footprint enemyArea = {0.0f, 0.0f, ENEMY_HALF_SIZE, ENEMY_HALF_SIZE};
      float spotX = 0.0f, spotZ = 0.0f;
      if (!findSpawnSpot(data, occupied, enemyArea, spotX, spotZ))
        findSpawnSpot(data, solid, enemyArea, spotX, spotZ);
      occupied.add({spotX, spotZ, ENEMY_HALF_SIZE, ENEMY_HALF_SIZE});

      //vector for the position of the ennemy
      fm_vec3_t pos = {
        obj.pos.x + spotX,
        obj.pos.y + offset,
        obj.pos.z + spotZ
      };

      data->enemyIds[i] = scene.addObject(prefab, pos, scale, {0, 0, 0, 1}); //spawns the ennemy
    }

    data->spawned = true;
  }

  static void despawnEnemies(Object &obj, Data *data, bool fromDestroy = false)
  {
    if (!data->spawned) return;

    syncDeadEnemies(obj, data);

    auto &scene = obj.getScene();
    for (uint8_t i = 0; i < data->enemyCount; i++)
    {
      if (data->enemyIds[i] != 0)
      {
        if (fromDestroy)
        {
          queuePendingEnemyRemoval(data->enemyIds[i]);
        }
        else if (Object *enemy = scene.getObjectById(data->enemyIds[i]))
        {
          scene.removeObject(*enemy);
        }
        data->enemyIds[i] = 0;
      }
    }

    data->spawned = false;
  }

  static uint8_t pickWeightedEnemyType(const Data *data)
  {
    float weights[ENEMY_COUNT] = {
      data->weightSmallFire > 0.0f ? data->weightSmallFire : 0.0f,
      data->weightCatNormal > 0.0f ? data->weightCatNormal : 0.0f,
      data->weightDogNormal > 0.0f ? data->weightDogNormal : 0.0f,
      data->weightCatHard > 0.0f ? data->weightCatHard : 0.0f,
      data->weightDogHard > 0.0f ? data->weightDogHard : 0.0f
    };

    // Dynamic difficulty scaling based on gPlayerDifficultyFactor (rooms/sec)
    // 0.03 = normal spawning (0% lift), 0.04 = +20% lift on hardest enemy
    constexpr float DIFF_BASELINE = 0.3f;
    constexpr float DIFF_STEP = 0.01f;
    constexpr float HARD_LIFT_PER_STEP = 0.05f;
    constexpr float MAX_HARD_LIFT = 1.0f;

    float t = (gPlayerDifficultyFactor - DIFF_BASELINE) / DIFF_STEP;
    if (t < 0.0f) t = 0.0f;

    float hardLift = t * HARD_LIFT_PER_STEP;
    if (hardLift > MAX_HARD_LIFT) hardLift = MAX_HARD_LIFT;

    if (hardLift > 0.0f && ENEMY_COUNT > 1)
    {
      for (uint8_t i = 0; i < ENEMY_COUNT; i++)
      {
        if (weights[i] <= 0.0f) continue; // keep disabled enemy types at 0
        float tier = (float)i / (float)(ENEMY_COUNT - 1);
        weights[i] *= (1.0f + hardLift * tier);
      }
    }

    float totalWeight = 0.0f;
    for (uint8_t i = 0; i < ENEMY_COUNT; i++)
      totalWeight += weights[i];

    // Fallback to uniform random if all weights are 0
    if (totalWeight <= 0.0f)
      return (uint8_t)(rand() % ENEMY_COUNT);

    float roll = randRange(0.0f, totalWeight);
    float cumulative = 0.0f;

    for (uint8_t i = 0; i < ENEMY_COUNT; i++)
    {
      if (weights[i] <= 0.0f) continue;
      cumulative += weights[i];
      if (roll <= cumulative)
        return i;
    }

    // Floating-point rounding fallback: return the last enabled enemy type
    for (uint8_t i = ENEMY_COUNT; i > 0; i--)
    {
      if (weights[i - 1] > 0.0f)
        return i - 1;
    }

    return 0;
  }

  void init(Object& obj, Data *data)
  {
    // If enemy memory was just reset for a new level, drop any leftover pending IDs
    bool anySaved = false;
    for (int i = 0; i < User::MAX_SAVED_ROOMS; i++)
    {
      if (User::gSavedRooms[i].used)
      {
        anySaved = true;
        break;
      }
    }
    if (!anySaved)
    {
      gPendingEnemyRemovalCount = 0;
    }

    if (data->roomSize <= 0.0f) data->roomSize = 10.0f;
    if (data->maxEnemies > User::MAX_ROOM_ENEMIES) data->maxEnemies = User::MAX_ROOM_ENEMIES;
    if (data->minEnemies > data->maxEnemies) data->minEnemies = data->maxEnemies;
    if (data->maxProps > User::MAX_ROOM_PROPS) data->maxProps = User::MAX_ROOM_PROPS;
    if (data->minProps > data->maxProps) data->minProps = data->maxProps;

    int16_t cellX = (int16_t)std::floor(obj.pos.x / data->roomSize + 0.5f);
    int16_t cellZ = (int16_t)std::floor(obj.pos.z / data->roomSize + 0.5f);
    uint8_t floor = User::gCurrentFloor;

    data->spawned = false;
    data->doorsSpawned = false;
    data->propsSpawned = false;
    data->healObjectId = 0;
    for (uint8_t d = 0; d < 4; d++)
      data->doorIds[d] = 0;
    data->saveIndex = -1;

    // 1. Check if this (floor, cellX, cellZ) was already visited/initialized before
    int freeSlot = -1;
    for (int i = 0; i < User::MAX_SAVED_ROOMS; i++)
    {
      const auto &slot = User::gSavedRooms[i];
      if (!slot.used)
      {
        if (freeSlot < 0) freeSlot = i;
        continue;
      }
      if (slot.floor == floor && slot.cellX == cellX && slot.cellZ == cellZ)
      {
        data->saveIndex = (int16_t)i;
        data->enemyCount = slot.enemyCount;
        data->aliveMask = slot.aliveMask;
        for (uint8_t k = 0; k < data->enemyCount; k++)
        {
          data->enemyTypes[k] = slot.enemyTypes[k];
          data->enemyIds[k] = 0;
        }

        data->propCount = slot.propCount;
        data->propAliveMask = slot.propAliveMask;
        for (uint8_t k = 0; k < data->propCount; k++)
        {
          data->props[k] = slot.props[k];
          data->propIds[k] = 0;
        }
        return;
      }
    }

    // 2. First time seeing this room: generate its enemy and prop lists and store them
    uint8_t range = data->maxEnemies - data->minEnemies;
    data->enemyCount = data->minEnemies + (range > 0 ? (uint8_t)(rand() % (range + 1)) : 0);
    data->aliveMask = (data->enemyCount > 0) ? (uint8_t)((1u << data->enemyCount) - 1u) : 0;

    for (uint8_t k = 0; k < data->enemyCount; k++)
    {
      data->enemyTypes[k] = pickWeightedEnemyType(data);
      data->enemyIds[k] = 0;
    }

    generateProps(obj, data);
    for (uint8_t k = 0; k < User::MAX_ROOM_PROPS; k++)
      data->propIds[k] = 0;

    if (freeSlot >= 0)
    {
      auto &slot = User::gSavedRooms[freeSlot];
      slot.used = true;
      slot.floor = floor;
      slot.cellX = cellX;
      slot.cellZ = cellZ;
      slot.enemyCount = data->enemyCount;
      slot.aliveMask = data->aliveMask;
      slot.healAvailable = User::getRoomHealEligible(floor, cellX, cellZ);
      for (uint8_t k = 0; k < data->enemyCount; k++)
        slot.enemyTypes[k] = data->enemyTypes[k];

      data->saveIndex = (int16_t)freeSlot;
      saveProps(data);
    }
  }

  void destroy(Object& obj, Data *data)
  {
    despawnProps(obj, data, true);
    despawnEnemies(obj, data, true);
    despawnDoors(obj, data, true);
    despawnHeal(obj, data, true);
    
    if (User::gCurrentRoomData == data)
      User::gCurrentRoomData = nullptr;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    flushPendingEnemyRemovals(obj);

    if (!gPlayerObj) return;

    bool onCurrentFloor = (data->saveIndex < 0 || data->saveIndex >= User::MAX_SAVED_ROOMS)
      || (User::gSavedRooms[data->saveIndex].floor == User::gCurrentFloor);

    if (!onCurrentFloor || !isPlayerInRoom(obj, data))
    {
      if (User::gCurrentRoomData == data)
        User::gCurrentRoomData = nullptr;
      despawnProps(obj, data);
      despawnEnemies(obj, data);
      despawnDoors(obj, data);
      despawnHeal(obj, data);
      return;
    }

    User::gCurrentRoomData = data;

    updateHeal(obj, data);

    if (!data->propsSpawned)
      spawnProps(obj, data);
    else
      syncProps(obj, data);

    if (!data->spawned)
    {
      spawnEnemies(obj, data);
      if (countAliveEnemies(data) > 0)
        spawnDoors(obj, data);
    }
    else
    {
      syncDeadEnemies(obj, data);
      if (data->doorsSpawned && countAliveEnemies(data) == 0)
        despawnDoors(obj, data);
    }
  }
}