#include "script/userScript.h"
#include "scene/sceneManager.h"
#include <vector>
#include <cstdlib>

namespace P64::Script::C3B25526DBF00284
{
  enum RoomType
  {
    HUB_ROOM = 0,
    CORRIDOR_ROOM = 1,
    DEADEND_ROOM = 2
  };

  struct RoomNode
  {
    int gridX;
    int gridZ;
    RoomType type;
    int dirX;
    int dirZ;
  };

  constexpr int MAX_GRID_CELLS = 25;

  P64_DATA(
      // Put your arguments and runtime values bound to an object here.
      // If you need them to show up in the editor, add a [[P64::Name("...")]] attribute.
      //
      // Types that can be set in the editor:
      // - uint8_t, int8_t, uint16_t, int16_t, uint32_t, int32_t
      // - float
      // - bool (checkbox)
      // - color_t (color picker, default e.g. `color_t tint = {255, 0, 0, 255};`)
      // - fm_vec3_t, fm_quat_t
      // - AssetRef<sprite_t>
      // - ObjectRef
      //
      // For numbers you can add [[P64::Range(0, 10)]] to edit them as a slider,
      // or [[P64::Min(0)]] / [[P64::Max(10)]] to only clamp the entered value.
      //
      // For unsigned integers (uint8_t/uint16_t/uint32_t) you can add a
      // [[P64::Bitmask("0=Fire, 1=Water, 2=Earth")]] attribute to edit them as a
      // named multi-select of bits instead of a plain number.
      //
      // [[P64::Group("Your Name")]] puts this and all following members into a group.
      // Until the next or an empty group ends it.
      //
      // Other types can be used but are not exposed in the editor.
      [[P64::Name("Room Size (m)")]] float roomSize = 10.0f;
      [[P64::Name("Max Rooms Per Floor")]]
      [[P64::Range(3, 10)]]
      uint8_t maxRoomsLimit = 5;

      RoomNode roomsInLevel[MAX_GRID_CELLS];
      uint8_t roomCount = 0;
      uint8_t currentMaxRooms = 5;)

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  bool isCellFree(const Data* data, int x, int z)
  {
    if (x < -2 || x > 2 || z < -2 || z > 2)
      return false;

    for (uint8_t i = 0; i < data->roomCount; i++)
    {
      if (data->roomsInLevel[i].gridX == x && data->roomsInLevel[i].gridZ == z)
        return false;
    }
    return true;
  }

  float getRotationY(int dirX, int dirZ)
  {
    if (dirZ == 1)
      return 0.0f;
    if (dirX == 1)
      return 1.570796f;
    if (dirZ == -1)
      return 3.141592f;
    if (dirX == -1)
      return -1.570796f;
    return 0.0f;
  }

  void spawnRoom(Object &obj, Data *data, int x, int z, RoomType type, int dirX, int dirZ)
  {
    if (data->roomCount >= MAX_GRID_CELLS) return;

    data->roomsInLevel[data->roomCount] = {x, z, type, dirX, dirZ};
    data->roomCount++;

    fm_vec3_t spawnPos = {
        obj.pos.x + (x * data->roomSize),
        obj.pos.y,
        obj.pos.z + (z * data->roomSize)};

    if (type == HUB_ROOM)
    {
      obj.getScene().addObject("prefabs/Hub"_prefab, spawnPos);
    }
    else if (type == CORRIDOR_ROOM)
    {
      obj.getScene().addObject("prefabs/Corridor"_prefab, spawnPos);
    }
    else
    {
      obj.getScene().addObject("prefabs/Room"_prefab, spawnPos);
    }
  }

  void tryExpandDirection(Object &obj, Data *data, int fromX, int fromZ, int dirX, int dirZ)
  {
    int nextX = fromX + dirX;
    int nextZ = fromZ + dirZ;

    if (!isCellFree(data, nextX, nextZ))
      return;

    RoomType chosenType;

    if (data->roomCount >= data->currentMaxRooms - 1)
    {
      chosenType = DEADEND_ROOM;
    }
    else
    {
      bool canContinueStraight = isCellFree(data, nextX + dirX, nextZ + dirZ);

      if (!canContinueStraight)
      {
        chosenType = DEADEND_ROOM;
      }
      else
      {
        chosenType = static_cast<RoomType>(rand() % 3);
      }
    }
    spawnRoom(obj, data, nextX, nextZ, chosenType, dirX, dirZ);
  }

  void init(Object &obj, Data *data)
  {
    // initialization, this is called once when the object spawns
    data->roomCount = 0;
    uint8_t range = (data->maxRoomsLimit > 3) ? (data->maxRoomsLimit - 2) : 1;
    data->currentMaxRooms = 3 + (rand() % range);

    spawnRoom(obj, data, 0, 0, HUB_ROOM, 0, 1);

    size_t iterator = 0;
    while (iterator < data->roomCount)
    {
      RoomNode current = data->roomsInLevel[iterator];

      if (current.type == HUB_ROOM)
      {
        tryExpandDirection(obj, data, current.gridX, current.gridZ, 0, 1);
        tryExpandDirection(obj, data, current.gridX, current.gridZ, 1, 0);
        tryExpandDirection(obj, data, current.gridX, current.gridZ, 0, -1);
        tryExpandDirection(obj, data, current.gridX, current.gridZ, -1, 0);
      }
      else if (current.type == CORRIDOR_ROOM)
      {
        tryExpandDirection(obj, data, current.gridX, current.gridZ, current.dirX, current.dirZ);
      }

      iterator++;
    }
  }

}