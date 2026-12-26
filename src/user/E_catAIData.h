#pragma once
#include "script/userScript.h"

namespace P64::User
{
  struct E_catAIData
  {
    [[P64::Name("Player")]]
    ObjectRef player;
    [[P64::Name("Initial Attack Delay")]]
    float initialAttackDelay = 0.5f;
    [[P64::Name("Starting Life")]]
    float startLife = 5.0f;
    [[P64::Name("Hit Range")]]
    float hitRange = 3.0f;
    [[P64::Name("Damage Per Hit")]]
    float damage = 1.0f;
    [[P64::Name("Player Knockback Speed")]]
    float playerKnockbackSpeed = 2.0f;
    [[P64::Name("Knockback Speed")]]
    float knockbackSpeed = 8.0f;
    [[P64::Name("Move Speed")]]
    float moveSpeed = 6.5f;
    [[P64::Name("Acceleration")]]
    float accel = 4.0f;
    // Each cat picks a random energy in this range: 0 = chill, 1 = energetic
    [[P64::Name("Min Energy"), P64::Range(0, 1)]]
    float minEnergy = 0.0f;
    [[P64::Name("Max Energy"), P64::Range(0, 1)]]
    float maxEnergy = 1.0f;

    float hitCooldown = 0.0f;
    float life = 0.0f;
    bool attacking = 0;
    float attackStartCooldown = 0.0f;
    float roomX = 0.0f;
    float roomZ = 0.0f;
    float wanderingTimer = 0.0f;
    float attackCooldown = 0.0f; // time before the cat can hit again
    int burstLeft = 0; // hits left in the current burst
    float fleeTimer = 0.0f; // runs away while above 0
    float stunTimer = 0.0f; // can't move or attack while above 0
    float corneredTimer = 0.0f;  // how long it has been stuck while fleeing
    float yaw = 0.0f; // angle the cat is facing

    float circleDir = 1.0f; // 1 or -1, which way it circles around the player
    float circleTimer = 0.0f; // time before circling the other way

    // Set from the energy in init()
    float attackWait = 0.0f;
    float wanderDist = 0.0f;
    float burstChance = 0.0f;

    float animAccum = 0.0f; // Used for stepped animation
  };
}
