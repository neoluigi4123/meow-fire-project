// PropData.h
#pragma once
#include "script/userScript.h"
#include <cstddef>

// Collision layers used in the project (mask bits are 1 << layer):
//   layer 0 = world (room meshes, heavy props that act like walls)
//   layer 1 = characters (player + enemies)
//   layer 2 = pushable props
// A pushable prop collider should use: maskRead = layer 0 + layer 2, maskWrite = layer 2.
// It should not read layer 1: character colliders have no rigid body, so the solver
// treats them as infinitely heavy and would shove the prop through walls.
static constexpr uint8_t PROP_LAYER_MASK = 1 << 2;

namespace P64::User
{
  struct PropData
  {
    [[P64::Group("Behaviour"), P64::Name("Pushable")]]
    bool pushable = true;
    // Spawn 'Replacement Prefab' (e.g. a "broken" version) when it breaks
    [[P64::Name("Spawn Replacement")]]
    bool spawnReplacement = false;
    // Off = the prop stays and its life refills (e.g. only spawns an effect)
    [[P64::Name("Remove On Break")]]
    bool removeOnBreak = true;
    // How many of 'Debris 1..4' are spawned when it breaks
    [[P64::Name("Debris Count"), P64::Range(0, 4)]]
    uint8_t debrisCount = 0;

    // 1 = moves as fast as the player walks into it, lower = feels heavier
    [[P64::Group("Push"), P64::Name("Push Factor"), P64::Range(0, 2)]]
    float pushFactor = 0.8f;
    [[P64::Name("Max Push Speed")]]
    float maxPushSpeed = 6.0f;
    // Extra distance around the player that counts as touching
    [[P64::Name("Touch Margin")]]
    float touchMargin = 0.12f;

    // How many damage points before it breaks
    [[P64::Group("Damage"), P64::Name("Life")]]
    int32_t life = 1;
    // Damage from player attacks (punch, water, dash). 0 = immune
    [[P64::Name("Hit Damage")]]
    int32_t hitDamage = 1;
    [[P64::Name("Hit Range")]]
    float hitRange = 1.2f;
    // Damage when the player rams it at or above 'Bump Speed' (zoomies). 0 = immune
    [[P64::Name("Bump Damage")]]
    int32_t bumpDamage = 1;
    [[P64::Name("Bump Speed")]]
    float bumpSpeed = 5.0f;
    // How hard a bump launches the prop (multiplies the player's speed)
    [[P64::Name("Bump Launch")]]
    float bumpLaunch = 1.3f;
    [[P64::Name("Bump Lift")]]
    float bumpLift = 2.0f;
    // Damage when the prop itself takes a sudden speed change of at least
    // 'Impact Speed' (falls, gets hit by another prop...). 0 = immune
    [[P64::Name("Impact Damage")]]
    int32_t impactDamage = 0;
    [[P64::Name("Impact Speed")]]
    float impactSpeed = 6.0f;
    // Damage each time the player starts pushing it. 0 = immune
    [[P64::Name("Push Damage")]]
    int32_t pushDamage = 0;

    // Spawned at the exact same position/rotation/scale
    [[P64::Group("Break"), P64::Name("Replacement Prefab")]]
    PrefabRef replacementPrefab;
    // Pieces spawned at the same position/rotation/scale
    [[P64::Name("Debris 1")]]
    PrefabRef debris1;
    [[P64::Name("Debris 2")]]
    PrefabRef debris2;
    [[P64::Name("Debris 3")]]
    PrefabRef debris3;
    [[P64::Name("Debris 4")]]
    PrefabRef debris4;
    // Random horizontal offset for each debris piece
    [[P64::Name("Debris Spread")]]
    float debrisSpread = 0.0f;

    // Speed given right after spawning, away from the player and up. Use on debris prefabs.
    [[P64::Group("Spawned Piece"), P64::Name("Spawn Kick")]]
    float spawnKick = 0.0f;
    // Removes the object after this many seconds. 0 = never. Use on debris prefabs.
    [[P64::Name("Despawn Time")]]
    float despawnTime = 0.0f;

    [[P64::Group("Fracture VFX"), P64::Name("Fracture Prefab")]]
    PrefabRef fracturePrefab;
    [[P64::Name("Fracture Color")]]
    color_t fractureColor = {255, 255, 255, 255};
    [[P64::Name("Fracture Duration (s)")]]
    float fractureDuration = 0.45f;
    [[P64::Name("Fracture Start Scale")]]
    float fractureStartScale = 0.4f;
    [[P64::Name("Fracture End Scale")]]
    float fractureEndScale = 1.6f;
    [[P64::Name("Fracture Rise")]]
    float fractureRise = 0.6f;
    [[P64::Name("Spawn Fracture")]]
    bool spawnFracture = false;
    // Off = the fracture uses its prefab's own scale/rotation
    [[P64::Name("Match Prop Transform")]]
    bool fractureMatchTransform = true;


    [[P64::Group("")]]
    bool wasTouching = false; // these 2 bools fill the 4 bytes started by the fracture bools
    bool kicked = false;
    int32_t curLife = 0;
    float age = 0.0f;
    float bumpCooldown = 0.0f;
    float hitCooldown = 0.0f;
    fm_vec3_t lastVel{};
    bool broken = false; // already broke, waiting for the engine to delete it
  };

  static_assert(sizeof(PrefabRef) == 4);
  static_assert(offsetof(PropData, debrisCount) == 3);
  static_assert(offsetof(PropData, pushFactor) == 4);
  static_assert(offsetof(PropData, replacementPrefab) == 4 + 13 * 4);
  static_assert(offsetof(PropData, despawnTime) == 4 + 20 * 4);
  static_assert(offsetof(PropData, fracturePrefab) == 88);
  static_assert(offsetof(PropData, fractureColor) == 92);
  static_assert(offsetof(PropData, spawnFracture) == 112);
  static_assert(offsetof(PropData, kicked) == 115);
  static_assert(offsetof(PropData, curLife) == 116);
}
