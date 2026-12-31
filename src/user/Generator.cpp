#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/charBody.h"
#include "levelHandlerData.h"
#include "CharacterData.h"
#include <cstdlib>
#include "Fade.h"
#include <cmath>

namespace P64::Script::C3B25526DBF00284
{
  enum RoomType
  {
    HUB_ROOM = 0, // 4 direction available
    CORRIDOR_ROOM = 1, // 2 direction available
    DEADEND_ROOM = 2, // 1 direction available
    HUB_STAIRS_ROOM = 3 // 4 direction available + Stairs
  };

  constexpr float ROOM_SIZE = 10.0f;
  constexpr int MAX_ROOMS_PER_FLOOR = 16;
  constexpr int MAX_FLOOR = 5;
  constexpr float STAIRS_HEIGHT = 2.0f;
  constexpr float UP_TRIGGER_Y = 1.5f;
  constexpr float DOWN_TRIGGER_Y = -0.5f;

  constexpr int8_t DIR_X[4] = { 0, 1, 0, -1 };
  constexpr int8_t DIR_Z[4] = { 1, 0, -1, 0 };

  const fm_quat_t ROT[4] = {
    { 0,  0,       0, 1       },  // door faces +Z (no turn)
    { 0,  0.7071f, 0, 0.7071f },  // door faces +X
    { 0,  1,       0, 0       },  // door faces -Z (half turn)
    { 0, -0.7071f, 0, 0.7071f },  // door faces -X
  };

  inline int opposite(int d) { return (d + 2) % 4; }

  struct OpenDoor
  {
    uint8_t room;
    uint8_t dir;
  };

  struct Room
  {
    int8_t x;
    int8_t z;
    uint8_t type;
    uint8_t rot;
    uint8_t depth;
    uint8_t doorMask;
    bool hasStairsUp;
    bool hasBoss;
  };

  static uint16_t perkIds[User::MAX_FLOOR_PERKS] = {};

  P64_DATA(
    [[P64::Name("Player")]]
    ObjectRef player;
    uint16_t stairsId;
    [[P64::Name("Rooms per floor"), P64::Range(5, 16)]]
    uint8_t roomsPerFloor = 10;
    [[P64::Name("Floor count"), P64::Range(1, 5)]]
    uint8_t floorCount = 3;
    uint8_t currentFloor;
    // 2/-2: stairs taken, waiting for the fade out. 1/-1: move the player next frame. 3: waiting for the fade in
    int8_t pendingMove;
    int8_t centerX;
    int8_t centerZ;

    Room rooms[MAX_FLOOR][MAX_ROOMS_PER_FLOOR];
    uint16_t roomIds[MAX_ROOMS_PER_FLOOR];
    uint16_t bossId;
    uint8_t roomCount[MAX_FLOOR];
  );

  bool isCellTaken(const Data *data, int floor, int x, int z, const OpenDoor *doors, int doorCount)
  {
    for (int i = 0; i < data->roomCount[floor]; i++)
    {
      const Room &r = data->rooms[floor][i];
      if (r.x == x && r.z == z)
        return true;
    }

    for (int i = 0; i < doorCount; i++)
    {
      const Room &from = data->rooms[floor][doors[i].room];
      if (from.x + DIR_X[doors[i].dir] == x && from.z + DIR_Z[doors[i].dir] == z)
        return true;
    }
    return false;
  }

  uint8_t addRoom(Data *data, int floor, int x, int z, uint8_t type, uint8_t rot, uint8_t depth, uint8_t doorMask = 0)
  {
    uint8_t idx = data->roomCount[floor]++;
    data->rooms[floor][idx] = { (int8_t)x, (int8_t)z, type, rot, depth, doorMask, false, false };
    return idx;
  }

  void generateFloor(Data *data, int floor, int startX, int startZ, uint8_t startRot)
  {
    const int target = data->roomsPerFloor;
    OpenDoor doors[MAX_ROOMS_PER_FLOOR];
    int doorCount = 0;

    data->roomCount[floor] = 0;
    uint8_t start = addRoom(data, floor, startX, startZ, floor == 0 ? HUB_ROOM : HUB_STAIRS_ROOM, startRot, 0);
    for (uint8_t d = 0; d < 4; d++)
      doors[doorCount++] = { start, d };

    while (doorCount > 0)
    {
      int pick = rand() % doorCount;
      OpenDoor door = doors[pick];
      doors[pick] = doors[--doorCount];

      const Room &from = data->rooms[floor][door.room];
      int d = door.dir;
      int x = from.x + DIR_X[d];
      int z = from.z + DIR_Z[d];
      uint8_t depth = from.depth + 1;

      int committed = data->roomCount[floor] + doorCount;

      int left = (d + 3) % 4;
      int right = (d + 1) % 4;
      bool aheadFree = !isCellTaken(data, floor, x + DIR_X[d], z + DIR_Z[d], doors, doorCount);
      bool hubFits = committed + 1 + 3 <= target && aheadFree
        && !isCellTaken(data, floor, x + DIR_X[left], z + DIR_Z[left], doors, doorCount)
        && !isCellTaken(data, floor, x + DIR_X[right], z + DIR_Z[right], doors, doorCount);
      bool corridorFits = committed + 1 + 1 <= target && aheadFree;

      uint8_t options[3];
      int optionCount = 0;
      if (hubFits) options[optionCount++] = HUB_ROOM;
      if (corridorFits) options[optionCount++] = CORRIDOR_ROOM;

      bool mustContinue = doorCount == 0 && data->roomCount[floor] + 1 < target;
      if (optionCount == 0 || !mustContinue) options[optionCount++] = DEADEND_ROOM;

      uint8_t type = options[rand() % optionCount];

      if (type == HUB_ROOM)
      {
        uint8_t mask = (uint8_t)((1u << d) | (1u << left) | (1u << right));
        uint8_t idx = addRoom(data, floor, x, z, HUB_ROOM, 0, depth, mask);
        doors[doorCount++] = { idx, (uint8_t)d };
        doors[doorCount++] = { idx, (uint8_t)left };
        doors[doorCount++] = { idx, (uint8_t)right };
      }
      else if (type == CORRIDOR_ROOM)
      {
        uint8_t mask = (uint8_t)(1u << d);
        uint8_t idx = addRoom(data, floor, x, z, CORRIDOR_ROOM, d, depth, mask);
        doors[doorCount++] = { idx, (uint8_t)d };
      }
      else
      {
        addRoom(data, floor, x, z, DEADEND_ROOM, opposite(d), depth, 0);
      }
    }
  }

  // picks the deepest dead end as the boss room. withStairs = false on the top floor (final boss, no way up)
  int placeBossRoom(Data *data, int floor, bool withStairs)
  {
    int best = -1;
    int ties = 0;
    for (int i = 0; i < data->roomCount[floor]; i++)
    {
      const Room &r = data->rooms[floor][i];
      if (r.type != DEADEND_ROOM) continue;

      if (best < 0 || r.depth > data->rooms[floor][best].depth)
      {
        best = i;
        ties = 1;
      }
      else if (r.depth == data->rooms[floor][best].depth && rand() % ++ties == 0)
      {
        best = i;
      }
    }
    if (best >= 0)
    {
      data->rooms[floor][best].hasBoss = true;
      data->rooms[floor][best].hasStairsUp = withStairs;
    }
    return best;
  }

  void spawnFloorPerks(Object &obj, Data *data, int roomIndex)
  {
    int f = data->currentFloor;
    const auto &fp = User::gFloorPerks[f];
    if (!fp.rolled || fp.claimed || perkIds[0] != 0) return;

    // 0 = Gauge fill rate, 1 = Speed, 2 = Attack delay, 3 = Attack damage, 4 = Normal attack, 5 = Spill water
    constexpr uint32_t PERK_PREFABS[6] = {
      "prefabs/Gauge_Up"_prefab,
      "prefabs/Speed_Up"_prefab,
      "prefabs/Attack_Speed_Up"_prefab,
      "prefabs/Attack_Up"_prefab,
      "prefabs/Attack_Normal"_prefab,
      "prefabs/Attack_Water"_prefab
    };

    const Room &r = data->rooms[f][roomIndex];
    float centerX = obj.pos.x + r.x * ROOM_SIZE;
    float centerZ = obj.pos.z + r.z * ROOM_SIZE;

    for (uint8_t i = 0; i < fp.count; i++)
    {
      fm_vec3_t perkPos = {
        centerX + fp.offsetX[i],
        obj.pos.y + 2.0f,
        centerZ + fp.offsetZ[i]
      };

      User::queuePerkSpawn(fp.types[i], (int8_t)f);
      perkIds[i] = obj.getScene().addObject(PERK_PREFABS[fp.types[i]], perkPos);
    }
  }

  void spawnRoom(Object &obj, Data *data, int i)
  {
    const Room &r = data->rooms[data->currentFloor][i];
    fm_vec3_t pos = {
      obj.pos.x + r.x * ROOM_SIZE,
      obj.pos.y,
      obj.pos.z + r.z * ROOM_SIZE
    };
    const float bossYaw = static_cast<float>(r.rot) * 1.57079632679f;
    constexpr float BOSS_LOCAL_X_OFFSET = 1.5f;
    constexpr float BOSS_LOCAL_Z_OFFSET = -2.0f;
    fm_vec3_t bossPos = {
      obj.pos.x + r.x * ROOM_SIZE + BOSS_LOCAL_X_OFFSET * cosf(bossYaw) + BOSS_LOCAL_Z_OFFSET * sinf(bossYaw),
      obj.pos.y + 0.5f,
      obj.pos.z + r.z * ROOM_SIZE - BOSS_LOCAL_X_OFFSET * sinf(bossYaw) + BOSS_LOCAL_Z_OFFSET * cosf(bossYaw)
    };

    uint32_t prefab = "prefabs/Hub_Stairs"_prefab;
    if (r.type == HUB_ROOM) {
      // Get a random hub prefab between the two options
      int randomValue = rand() % 2;
      if (randomValue == 0) {
        prefab = "prefabs/Hub"_prefab;
      } else {
        prefab = "prefabs/Hub_2"_prefab;
      }
    }
    else if (r.type == CORRIDOR_ROOM) prefab = "prefabs/Corridor"_prefab;
    else if (r.type == DEADEND_ROOM) {
      // Get a random deadend prefab between the two options
      int randomValue = rand() % 2;
      if (randomValue == 0) {
        prefab = "prefabs/Room"_prefab;
      } else {
        prefab = "prefabs/Room_2"_prefab;
      }
    }
    else if (r.type == HUB_STAIRS_ROOM) prefab = "prefabs/Hub_Stairs"_prefab;

    int16_t worldCellX = (int16_t)floorf(pos.x / ROOM_SIZE + 0.5f);
    int16_t worldCellZ = (int16_t)floorf(pos.z / ROOM_SIZE + 0.5f);
    uint8_t features = 0;
    if (r.type == HUB_STAIRS_ROOM) features |= User::ROOM_HAS_STAIRS_DOWN;
    if (r.hasStairsUp) features |= User::ROOM_HAS_STAIRS_UP;
    if (r.hasBoss) features |= User::ROOM_HAS_BOSS;
    User::setRoomDoorMask(data->currentFloor, worldCellX, worldCellZ, r.doorMask, r.type == DEADEND_ROOM && r.depth >= 2, features);

    data->roomIds[i] = obj.getScene().addObject(prefab, pos, {1, 1, 1}, ROT[r.rot]);

    // the next floor's Hub_Stairs uses this same rotation so both ramps overlap
    if (r.hasStairsUp)
      data->stairsId = obj.getScene().addObject("prefabs/Stairs"_prefab, pos, {1, 1, 1}, ROT[opposite(r.rot)]);

    if (r.hasBoss)
    {
      if (!User::isFloorBossDefeated(data->currentFloor) && data->bossId == 0)
      {
        data->bossId = obj.getScene().addObject("prefabs/bossFire"_prefab, bossPos, {1, 1, 1}, ROT[r.rot]);
      }
      else if (User::isFloorBossDefeated(data->currentFloor) && !User::isFloorPerkClaimed(data->currentFloor))
      {
        spawnFloorPerks(obj, data, i);
      }
    }
  }

  void removeById(Object &obj, uint16_t &id)
  {
    if (id == 0) return;
    Object *o = obj.getScene().getObjectById(id);
    if (o) obj.getScene().removeObject(*o);
    id = 0;
  }

  void despawnRoom(Object &obj, Data *data, int i)
  {
    removeById(obj, data->roomIds[i]);
    if (data->rooms[data->currentFloor][i].hasStairsUp)
      removeById(obj, data->stairsId);

    if (data->rooms[data->currentFloor][i].hasBoss)
    {
      if (!User::isFloorBossDefeated(data->currentFloor))
        removeById(obj, data->bossId);
      else
        data->bossId = 0;
      for (int k = 0; k < User::MAX_FLOOR_PERKS; k++)
        removeById(obj, perkIds[k]);
    }
  }

  // only the 3x3 rooms around centerX/centerZ exist, the others are removed for obvious optimization reason ☝️🤓
  void updateVisibleRooms(Object &obj, Data *data)
  {
    int f = data->currentFloor;
    for (int i = 0; i < data->roomCount[f]; i++)
    {
      const Room &r = data->rooms[f][i];
      bool near = abs(r.x - data->centerX) <= 1 && abs(r.z - data->centerZ) <= 1;
      if (near && data->roomIds[i] == 0) spawnRoom(obj, data, i);
      else if (!near && data->roomIds[i] != 0) despawnRoom(obj, data, i);
    }
  }

  void changeFloor(Object &obj, Data *data, int newFloor, int8_t move)
  {
    for (int i = 0; i < data->roomCount[data->currentFloor]; i++)
      despawnRoom(obj, data, i);

    // the player keeps its x/z, so the 3x3 stays centered on the same cell
    data->currentFloor = newFloor;
    User::gCurrentFloor = newFloor;
    updateVisibleRooms(obj, data);

    // the new rooms only exist next frame, the player is moved then
    data->pendingMove = move;
  }

  void init(Object &obj, Data *data)
  {
    User::resetLevelEnemyMemory();
    User::gCurrentFloor = 0;
    
    if (data->roomsPerFloor < 5) data->roomsPerFloor = 5;
    if (data->roomsPerFloor > MAX_ROOMS_PER_FLOOR) data->roomsPerFloor = MAX_ROOMS_PER_FLOOR;
    if (data->floorCount < 1) data->floorCount = 1;
    if (data->floorCount > MAX_FLOOR) data->floorCount = MAX_FLOOR;
    User::gFloorCount = data->floorCount;

    srand((uint32_t)get_ticks());

    data->stairsId = 0;
    data->bossId = 0;

    // each upper floor starts on the cell of the stairs room below it
    int startX = 0;
    int startZ = 0;
    uint8_t startRot = 0;
    for (int f = 0; f < data->floorCount; f++)
    {
      generateFloor(data, f, startX, startZ, startRot);
      bool isTopFloor = f == data->floorCount - 1;
      int s = placeBossRoom(data, f, !isTopFloor);
      if (!isTopFloor)
      {
        if (s >= 0)
        {
          const Room &stairs = data->rooms[f][s];
          startX = stairs.x;
          startZ = stairs.z;
          startRot = opposite(stairs.rot);
        }
      }
      for (int i = 0; i < User::MAX_FLOOR_PERKS; i++) perkIds[i] = 0;
    }

    for (int i = 0; i < MAX_ROOMS_PER_FLOOR; i++) data->roomIds[i] = 0;
    data->stairsId = 0;
    data->currentFloor = 0;
    data->pendingMove = 0;

    // the player starts in the first room, the first update re-centers on its real cell anyway
    data->centerX = 0;
    data->centerZ = 0;
    updateVisibleRooms(obj, data);
  }

  void update(Object &obj, Data *data, float deltaTime)
  {
    User::gCurrentBossId = data->bossId;

    Object *player = data->player.get();
    if (!player) return;

    // pendingMove = 3: on the new floor, the player stays frozen until the screen is uncovered
    if (data->pendingMove == 3)
    {
      if (User::Fade::isIdle())
      {
        data->pendingMove = 0;
        gPlayerMovable = true;
      }
      return;
    }

    // pendingMove = 2 / -2: stairs were taken, wait for the screen to be covered before swapping floors
    if (data->pendingMove == 2 || data->pendingMove == -2)
    {
      if (User::Fade::isBlack())
      {
        int8_t move = data->pendingMove / 2;
        changeFloor(obj, data, data->currentFloor + move, move);
      }
      return;
    }

    if (data->pendingMove != 0)
    {
      // same x/z, only the height changes: the player lands on the other ramp
      fm_vec3_t pos = player->pos;
      pos.y += data->pendingMove > 0 ? -STAIRS_HEIGHT : STAIRS_HEIGHT;

      auto *cb = player->getComponent<P64::Comp::CharBody>();
      if (cb) cb->getBody().teleport(pos, false);
      else player->pos = pos;

      data->pendingMove = 3;
      User::Fade::in(0.25f);
      return;
    }

    int cellX = (int)floorf((player->pos.x - obj.pos.x) / ROOM_SIZE + 0.5f);
    int cellZ = (int)floorf((player->pos.z - obj.pos.z) / ROOM_SIZE + 0.5f);
    if (cellX != data->centerX || cellZ != data->centerZ)
    {
      data->centerX = cellX;
      data->centerZ = cellZ;
      updateVisibleRooms(obj, data);
    }

    float y = player->pos.y - obj.pos.y;
    int f = data->currentFloor;

    User::gPlayerInBossRoom = false;
    for (int i = 0; i < data->roomCount[f]; i++)
    {
      const Room &r = data->rooms[f][i];
      if (r.hasBoss && r.x == cellX && r.z == cellZ) User::gPlayerInBossRoom = true;
    }

    // stairs up: same cell as the next floor's Hub_Stairs. stairs down: this floors Hub_Stairs (room 0)
    if (f + 1 < data->floorCount && y >= UP_TRIGGER_Y
      && cellX == data->rooms[f + 1][0].x && cellZ == data->rooms[f + 1][0].z)
    {
      data->pendingMove = 2;
      gPlayerMovable = false;
      User::Fade::out(0.25f);
    }
    else if (f > 0 && y <= DOWN_TRIGGER_Y
      && cellX == data->rooms[f][0].x && cellZ == data->rooms[f][0].z)
    {
      data->pendingMove = -2;
      gPlayerMovable = false;
      User::Fade::out(0.25f);
    }

    // Perks
    const auto &fp = User::gFloorPerks[f];
    if (fp.rolled && !fp.claimed && perkIds[0] == 0)
    {
      for (int i = 0; i < data->roomCount[f]; i++)
      {
        if (data->rooms[f][i].hasBoss && data->roomIds[i] != 0)
        {
          spawnFloorPerks(obj, data, i);
          break;
        }
      }
    }
    else if (fp.claimed)
    {
      for (int k = 0; k < User::MAX_FLOOR_PERKS; k++) perkIds[k] = 0;
    }
  }

}
