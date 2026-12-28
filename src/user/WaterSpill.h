#pragma once
#include "script/userScript.h"

namespace P64::User
{
  constexpr int WATER_MAX_SHOTS = 4;
  constexpr int WATER_MAX_HITS = 12;

  struct WaterShot
  {
    bool active;
    fm_vec3_t pos;
    float radius;
    float dirX, dirZ;
    uint8_t hitCount;
    uint16_t hitIds[WATER_MAX_HITS];
  };

  inline WaterShot gWaterShots[WATER_MAX_SHOTS]{};
  inline float gWaterPendingYaw = 0.0f;

  // Returns the slot of the new shot, -1 if they are all used
  inline int8_t waterShotStart(const fm_vec3_t &pos, float radius, float dirX, float dirZ)
  {
    for (int8_t i = 0; i < WATER_MAX_SHOTS; ++i) {
      WaterShot &s = gWaterShots[i];
      if (s.active) continue;
      s = {true, pos, radius, dirX, dirZ, 0, {}};
      return i;
    }
    return -1;
  }

  inline void waterShotEnd(int8_t slot)
  {
    if (slot >= 0) gWaterShots[slot].active = false;
  }

  // True if a shot touches the enemy for the first time. dirX/dirZ get the shot direction, for the knockback
  inline bool waterShotHits(const Object &obj, float objRadius, float &dirX, float &dirZ)
  {
    for (auto &s : gWaterShots) {
      if (!s.active || s.hitCount >= WATER_MAX_HITS) continue;

      float toX = obj.pos.x - s.pos.x;
      float toZ = obj.pos.z - s.pos.z;
      float range = s.radius + objRadius;
      if (toX * toX + toZ * toZ > range * range) continue;

      bool alreadyHit = false;
      for (uint8_t i = 0; i < s.hitCount; ++i) {
        if (s.hitIds[i] == obj.id) { alreadyHit = true; break; }
      }
      if (alreadyHit) continue;

      s.hitIds[s.hitCount++] = obj.id;
      dirX = s.dirX;
      dirZ = s.dirZ;
      return true;
    }
    return false;
  }
}
