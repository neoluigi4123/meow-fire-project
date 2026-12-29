#pragma once
#include "script/userScript.h"

namespace P64::User
{
  struct FractureParams
  {
    float duration = 0.45f;
    float startScale = 0.4f;
    float endScale = 1.6f;
    float rise = 0.6f;
  };

  constexpr int FRACTURE_MAX_PENDING = 16;

  struct FracturePending
  {
    uint16_t objId;
    color_t color;
    FractureParams params;
  };

  inline FracturePending gFracturePending[FRACTURE_MAX_PENDING]{};

  // Returns the new object's id (0 if nothing could be spawned)
  inline uint16_t spawnFracture(
    Scene &scene, uint32_t prefab, const fm_vec3_t &pos, color_t color,
    const FractureParams &params = {}, const fm_vec3_t &scale = {1, 1, 1}, const fm_quat_t &rot = {0, 0, 0, 1})
  {
    if (!AssetManager::getByIndex(prefab)) return 0; // empty/invalid prefab reference: skip instead of crashing
    for (auto &p : gFracturePending) {
      if (p.objId != 0) continue;
      uint16_t id = scene.addObject(prefab, pos, scale, rot);
      p = {id, color, params};
      return id;
    }
    return 0;
  }

  // Called by the VFX script's init(). Returns false if the object was placed by hand in the editor
  inline bool takeFracturePending(uint16_t objId, color_t &color, FractureParams &params)
  {
    for (auto &p : gFracturePending) {
      if (p.objId != objId) continue;
      color = p.color;
      params = p.params;
      p.objId = 0;
      return true;
    }
    return false;
  }
}
