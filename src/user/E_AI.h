// E_AI.h - shared base for every enemy AI
//
// In your enemy script, write one function per player attack:
//   static void attack0(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
// then call this once in update():
//   User::runEnemyAI(obj, data, deltaTime, attack0, attack1, attack2, attack3);
//
// Your Data struct needs an 'ObjectRef player' member.
#pragma once
#include "script/userScript.h"
#include "CharacterData.h"
#include <cmath>

namespace P64::User
{
  struct PlayerInfo
  {
    fm_vec3_t pos; // world position
    float yaw; // facing angle in radians, forward is (sin(yaw), cos(yaw)) on X/Z
    float speed; // current horizontal speed in units/s
    int attack; // 0 = none, 1 = punch, 2 = spill water (3 = unused for now)
    bool zoomies; // player is in zoomies mode (touching it can hurt enemies)
    int bounceCombo;// multiplicator to deal more damage when bouncing
  };

  inline void addPlayerKnockback(const Object &enemy, float speed)
  {
    float knockX = gPlayerX - enemy.pos.x;
    float knockZ = gPlayerZ - enemy.pos.z;
    float length = std::sqrt(knockX * knockX + knockZ * knockZ);
    if (length <= 0.001f) return;

    gPlayerKnockbackX += (knockX / length) * speed;
    gPlayerKnockbackZ += (knockZ / length) * speed;
  }

  // Fills 'out' with the player's current values. Returns false if there is no player.
  inline bool loadPlayer(const ObjectRef &ref, PlayerInfo &out)
  {
    Object *playerObj = ref.get();
    if (!playerObj) playerObj = gPlayerObj;
    if (!playerObj) return false;

    auto *playerData = playerObj->getScriptData<CharacterData>();
    if (!playerData) return false;

    out.pos = playerObj->pos;
    out.yaw = playerData->curYaw;
    out.speed = std::sqrt(playerData->velX * playerData->velX + playerData->velZ * playerData->velZ);
    out.attack = playerData->attack;
    out.zoomies = playerData->zoomies;
    out.bounceCombo = playerData->bounceCombo;
    return true;
  }

  // Loads the player, then calls the function matching their current attack.
  // attack1-3 run for a single frame per button press, attack0 runs on every other frame.
  template<typename Data, typename Func>
  inline void runEnemyAI(Object &obj, Data *data, float deltaTime,
                         Func attack0, Func attack1, Func attack2, Func attack3)
  {
    PlayerInfo player;
    if (!loadPlayer(data->player, player)) return;

    switch (player.attack)
    {
      case 0: attack0(obj, data, player, deltaTime); break;
      case 1: attack1(obj, data, player, deltaTime); break;
      case 2: attack2(obj, data, player, deltaTime); break;
      case 3: attack3(obj, data, player, deltaTime); break;
    }
  }
}
