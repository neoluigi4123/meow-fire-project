#pragma once
#include "script/userScript.h"

namespace P64::User
{
  inline constexpr uint8_t MAX_ROOM_ENEMIES = 8;
  inline constexpr int MAX_SAVED_ROOMS = 128;
  inline constexpr int MAX_FLOORS = 5;

  struct SavedRoomState
  {
    int16_t cellX;
    int16_t cellZ;
    uint8_t floor;
    uint8_t enemyCount;
    uint8_t aliveMask;
    uint8_t enemyTypes[MAX_ROOM_ENEMIES];
    bool used;
  };

  inline SavedRoomState gSavedRooms[MAX_SAVED_ROOMS] = {};
  inline uint8_t gCurrentFloor = 0;
  inline bool gFloorBossDefeated[MAX_FLOORS] = {};

  struct RoomDoorInfo
  {
    int16_t cellX;
    int16_t cellZ;
    uint8_t floor;
    uint8_t doorMask; // bit 0: +Z, bit 1: +X, bit 2: -Z, bit 3: -X
    bool used;
  };

  inline RoomDoorInfo gRoomDoorInfos[MAX_SAVED_ROOMS] = {};

  inline void setRoomDoorMask(uint8_t floor, int16_t cellX, int16_t cellZ, uint8_t doorMask)
  {
    for (int i = 0; i < MAX_SAVED_ROOMS; i++)
    {
      if (!gRoomDoorInfos[i].used ||
          (gRoomDoorInfos[i].floor == floor && gRoomDoorInfos[i].cellX == cellX && gRoomDoorInfos[i].cellZ == cellZ))
      {
        gRoomDoorInfos[i] = { cellX, cellZ, floor, doorMask, true };
        return;
      }
    }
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
      gFloorBossDefeated[i] = false;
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
    [[P64::Name("Min Enemies"), P64::Range(0, 8)]]
    uint8_t minEnemies = 0;
    [[P64::Name("Max Enemies"), P64::Range(0, 8)]]
    uint8_t maxEnemies = 3;

    uint16_t doorIds[4]{}; // 0: +X, 1: -X, 2: +Z, 3: -Z
    bool doorsSpawned = false;

    bool spawned = false;
    int16_t saveIndex = -1;
    uint8_t enemyCount = 0;
    uint8_t aliveMask = 0;
    uint8_t enemyTypes[MAX_ROOM_ENEMIES] = {};
    uint16_t enemyIds[MAX_ROOM_ENEMIES] = {};
  };
}