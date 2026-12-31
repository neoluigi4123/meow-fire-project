#pragma once
#include "script/userScript.h"
#include <cstdlib>

namespace P64::User
{
  inline constexpr uint8_t MAX_ROOM_ENEMIES = 8;
  inline constexpr uint8_t MAX_ROOM_PROPS = 8;
  inline constexpr int MAX_SAVED_ROOMS = 128;
  inline constexpr int MAX_FLOORS = 5;

  struct PropState
  {
    uint8_t type;
    fm_vec3_t offset;
    fm_quat_t rot;
  };

  struct SavedRoomState
  {
    int16_t cellX;
    int16_t cellZ;
    uint8_t floor;
    uint8_t enemyCount;
    uint8_t aliveMask;
    uint8_t enemyTypes[MAX_ROOM_ENEMIES];
    uint8_t propCount;
    uint8_t propAliveMask;
    PropState props[MAX_ROOM_PROPS];
    bool healAvailable;
    bool used;
  };

  inline SavedRoomState gSavedRooms[MAX_SAVED_ROOMS] = {};
  inline uint8_t gCurrentFloor = 0;
  inline uint8_t gFloorCount = 1;
  inline bool gFloorBossDefeated[MAX_FLOORS] = {};
  inline bool gFloorBossTimerBonusAwarded[MAX_FLOORS] = {};

  inline constexpr int MAX_FLOOR_PERKS = 4;

  struct FloorPerkState
  {
    bool rolled = false;
    bool claimed = false;
    uint8_t count = 0;
    uint8_t types[MAX_FLOOR_PERKS] = {};
    float offsetX[MAX_FLOOR_PERKS] = {};
    float offsetZ[MAX_FLOOR_PERKS] = {};
  };

  inline FloorPerkState gFloorPerks[MAX_FLOORS] = {};

  struct PendingPerkSpawn
  {
    uint8_t perkType = 0;
    int8_t floor = -1;
  };

  inline PendingPerkSpawn gPendingPerks[8] = {};
  inline int gPendingPerkRead = 0;
  inline int gPendingPerkWrite = 0;

  inline void queuePerkSpawn(uint8_t perkType, int8_t floor)
  {
    int next = (gPendingPerkWrite + 1) % 8;
    if (next == gPendingPerkRead) return;
    gPendingPerks[gPendingPerkWrite] = { perkType, floor };
    gPendingPerkWrite = next;
  }

  inline bool popPerkSpawn(PendingPerkSpawn &out)
  {
    if (gPendingPerkRead == gPendingPerkWrite) return false;
    out = gPendingPerks[gPendingPerkRead];
    gPendingPerkRead = (gPendingPerkRead + 1) % 8;
    return true;
  }

  inline void rollFloorPerks(uint8_t floor, uint8_t count, int8_t attackPerk = -1)
  {
    if (floor >= MAX_FLOORS) return;
    auto &fp = gFloorPerks[floor];
    if (fp.rolled) return;

    if (count > MAX_FLOOR_PERKS) count = MAX_FLOOR_PERKS;
    uint8_t pool[4] = { 0, 1, 2, 3 };
    for (int i = 3; i > 0; --i)
    {
      int j = std::rand() % (i + 1);
      uint8_t tmp = pool[i];
      pool[i] = pool[j];
      pool[j] = tmp;
    }

    constexpr float SPAWN_RADIUS = 3.0f; // keeps perks inside the 10x10 room walls
    constexpr float MIN_APART_SQ = 1.5f * 1.5f;

    fp.rolled = true;
    fp.claimed = false;
    fp.count = count;
    for (uint8_t i = 0; i < count; ++i)
    {
      fp.types[i] = pool[i];

      float rx = 0.0f, rz = 0.0f;
      for (int attempt = 0; attempt < 8; ++attempt)
      {
        rx = ((float)std::rand() / (float)RAND_MAX * 2.0f - 1.0f) * SPAWN_RADIUS;
        rz = ((float)std::rand() / (float)RAND_MAX * 2.0f - 1.0f) * SPAWN_RADIUS;

        bool tooClose = false;
        for (uint8_t prev = 0; prev < i; ++prev)
        {
          float dx = rx - fp.offsetX[prev];
          float dz = rz - fp.offsetZ[prev];
          if (dx * dx + dz * dz < MIN_APART_SQ) { tooClose = true; break; }
        }
        if (!tooClose) break;
      }
      fp.offsetX[i] = rx;
      fp.offsetZ[i] = rz;
    }
    if (attackPerk >= 0) fp.types[count - 1] = attackPerk;
  }

  inline void claimFloorPerk(uint8_t floor)
  {
    if (floor < MAX_FLOORS)
      gFloorPerks[floor].claimed = true;
  }

  inline bool isFloorPerkClaimed(uint8_t floor)
  {
    return floor < MAX_FLOORS && gFloorPerks[floor].claimed;
  }
  
  inline constexpr uint8_t ROOM_HAS_STAIRS_DOWN = 1 << 0;
  inline constexpr uint8_t ROOM_HAS_STAIRS_UP = 1 << 1;
  inline constexpr uint8_t ROOM_HAS_BOSS = 1 << 2;

  struct RoomDoorInfo
  {
    int16_t cellX;
    int16_t cellZ;
    uint8_t floor;
    uint8_t doorMask; // bit 0: +Z, bit 1: +X, bit 2: -Z, bit 3: -X
    bool healEligible;
    bool used;
    uint8_t features; // ROOM_HAS_* bits
  };

  inline RoomDoorInfo gRoomDoorInfos[MAX_SAVED_ROOMS] = {};

  inline void setRoomDoorMask(uint8_t floor, int16_t cellX, int16_t cellZ, uint8_t doorMask, bool healEligible, uint8_t features)
  {
    for (int i = 0; i < MAX_SAVED_ROOMS; i++)
    {
      if (!gRoomDoorInfos[i].used ||
          (gRoomDoorInfos[i].floor == floor && gRoomDoorInfos[i].cellX == cellX && gRoomDoorInfos[i].cellZ == cellZ))
      {
        gRoomDoorInfos[i] = { cellX, cellZ, floor, doorMask, healEligible, true, features };
        return;
      }
    }
  }

  inline bool getRoomHealEligible(uint8_t floor, int16_t cellX, int16_t cellZ)
  {
    for (int i = 0; i < MAX_SAVED_ROOMS; i++)
    {
      if (gRoomDoorInfos[i].used &&
          gRoomDoorInfos[i].floor == floor && gRoomDoorInfos[i].cellX == cellX && gRoomDoorInfos[i].cellZ == cellZ)
        return gRoomDoorInfos[i].healEligible;
    }
    return false;
  }

  inline uint8_t getRoomFeatures(uint8_t floor, int16_t cellX, int16_t cellZ)
  {
    for (int i = 0; i < MAX_SAVED_ROOMS; i++)
    {
      if (gRoomDoorInfos[i].used &&
          gRoomDoorInfos[i].floor == floor && gRoomDoorInfos[i].cellX == cellX && gRoomDoorInfos[i].cellZ == cellZ)
        return gRoomDoorInfos[i].features;
    }
    return 0;
  }

  inline uint8_t getRoomDoorMask(uint8_t floor, int16_t cellX, int16_t cellZ)
  {
    for (int i = 0; i < MAX_SAVED_ROOMS; i++)
    {
      if (gRoomDoorInfos[i].used &&
          gRoomDoorInfos[i].floor == floor && gRoomDoorInfos[i].cellX == cellX && gRoomDoorInfos[i].cellZ == cellZ)
        return gRoomDoorInfos[i].doorMask;
    }
    return 0;
  }

  inline void markRoomHealTaken(int16_t saveIndex)
  {
    if (saveIndex >= 0 && saveIndex < MAX_SAVED_ROOMS && gSavedRooms[saveIndex].used)
      gSavedRooms[saveIndex].healAvailable = false;
  }

  inline void setFloorBossDefeated(uint8_t floor, bool defeated = true)
  {
    if (floor < MAX_FLOORS)
      gFloorBossDefeated[floor] = defeated;
  }

  inline bool isFloorBossDefeated(uint8_t floor)
  {
    return floor < MAX_FLOORS && gFloorBossDefeated[floor];
  }

  inline void resetLevelEnemyMemory()
  {
    for (int i = 0; i < MAX_SAVED_ROOMS; i++)
    {
      gSavedRooms[i].used = false;
      gRoomDoorInfos[i].used = false;
    }
    for (int i = 0; i < MAX_FLOORS; i++)
    {
      gFloorBossDefeated[i] = false;
      gFloorBossTimerBonusAwarded[i] = false;
      gFloorPerks[i] = {};
    }
    gPendingPerkRead = 0;
    gPendingPerkWrite = 0;
  }

  struct levelHandlerData
  {
    [[P64::Name("Room Size")]]
    float roomSize = 10.0f;
    [[P64::Name("Spawn Margin")]]
    float spawnMargin = 2.0f;

    [[P64::Group("Enemy Spawn Settings"), P64::Name("Small Fire Weight"), P64::Range(0.0f, 100.0f)]]
    float weightSmallFire = 1.0f;
    [[P64::Name("Cat Weight"), P64::Range(0.0f, 100.0f)]]
    float weightCatNormal = 1.0f;
    [[P64::Name("Dog Weight"), P64::Range(0.0f, 100.0f)]]
    float weightDogNormal = 1.0f;
    [[P64::Name("Cat Hard Weight"), P64::Range(0.0f, 100.0f)]]
    float weightCatHard = 1.0f;
    [[P64::Name("Dog Hard Weight"), P64::Range(0.0f, 100.0f)]]
    float weightDogHard = 1.0f;

    [[P64::Group("Prop Spawn Settings"), P64::Name("Table Weight"), P64::Range(0.0f, 100.0f)]]
    float weightTable = 1.0f;
    [[P64::Name("TV Weight"), P64::Range(0.0f, 100.0f)]]
    float weightTV = 1.0f;
    [[P64::Name("Fridge Weight"), P64::Range(0.0f, 100.0f)]]
    float weightFridge = 1.0f;
    [[P64::Name("TV On Table Chance"), P64::Range(0.0f, 1.0f)]]
    float tvOnTableChance = 0.5f;

    // Keep all uint8_t fields together AFTER all floats (4 bytes total -> 4-byte aligned, no gaps)
    [[P64::Group("Enemy Spawn Settings"), P64::Name("Min Enemies"), P64::Range(0, 8)]]
    uint8_t minEnemies = 0;
    [[P64::Name("Max Enemies"), P64::Range(0, 8)]]
    uint8_t maxEnemies = 3;

    [[P64::Group("Prop Spawn Settings"), P64::Name("Min Props"), P64::Range(0, 8)]]
    uint8_t minProps = 0;
    [[P64::Name("Max Props"), P64::Range(0, 8)]]
    uint8_t maxProps = 3;

    uint16_t doorIds[4]{}; // 0: +X, 1: -X, 2: +Z, 3: -Z
    bool doorsSpawned = false;
    bool propsSpawned = false;

    bool spawned = false;
    int16_t saveIndex = -1;
    uint16_t healObjectId = 0;
    uint8_t enemyCount = 0;
    uint8_t aliveMask = 0;
    uint8_t enemyTypes[MAX_ROOM_ENEMIES] = {};
    uint16_t enemyIds[MAX_ROOM_ENEMIES] = {};
    uint8_t propCount = 0;
    uint8_t propAliveMask = 0;
    PropState props[MAX_ROOM_PROPS] = {};
    uint16_t propIds[MAX_ROOM_PROPS] = {};
  };
  inline levelHandlerData* gCurrentRoomData = nullptr;
  inline uint16_t gCurrentBossId = 0;
  inline bool gPlayerInBossRoom = false; // player is in the room with the stairs up, set by the Generator
}