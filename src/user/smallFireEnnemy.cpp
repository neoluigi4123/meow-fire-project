#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/charBody.h"
#include "scene/components/animModel.h"
#include "E_AI.h"
#include "smallFireEnnemyData.h"
#include "GameManagerData.h"
#include "WaterSpill.h"
#include <cmath>
#include <cstdlib>

static inline void setAnim(P64::Object &obj, int16_t idx)
{
  if (auto *anim = obj.getComponent<P64::Comp::AnimModel>()) {
    if (anim->getMainAnim() != anim->getAnim(idx)) anim->setMainAnim(idx);
  }
}

namespace P64::Script::CE5A60454AE1A1B4
{
  P64_DATA_TYPE(User::smallFireEnnemyData);

  constexpr float ZOOMIES_HIT_COOLDOWN = 0.35f; // seconds between two zoomies contact hits
  constexpr float PUNCH_ANGLE = 0.55f; // how much in front of the player we must be (1 = straight ahead)
  constexpr float WATER_HIT_RADIUS = 0.5f;

  static float random01()
  {
    return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
  }

  // Fills the zoomies gauge and removes the fire
  static void putOut(Object &obj, Data *data)
  {
    data->life = 0.0f;
    gZoomiesGaugeGain += data->zoomiesReward;
    User::addScore(10);
    obj.remove();
  }

  // Removes life (with the player's damage perk)
  static void applyHit(Object &obj, Data *data, float damageMult)
  {
    data->life -= data->damage * gPlayerDamageFactor * damageMult;
    if (data->life <= 0.0f) putOut(obj, data);
  }

  // Damages the fire if it is in range and in front of the player
  static bool takeHit(Object &obj, Data *data, const User::PlayerInfo &player, float damageMult = 1.0f, float maxRange = -1.0f, bool checkCone = true)
  {
    if (data->hitCooldown > 0.0f) return false;

    float range = (maxRange > 0.0f) ? maxRange : data->hitRange;
    float toX = obj.pos.x - player.pos.x;
    float toZ = obj.pos.z - player.pos.z;
    float dist = std::sqrt(toX * toX + toZ * toZ);
    if (dist > range) return false;

    if (checkCone && dist >= 0.001f) {
      float dot = (std::sin(player.yaw) * toX + std::cos(player.yaw) * toZ) / dist;
      if (dot < PUNCH_ANGLE) return false;
    }

    applyHit(obj, data, damageMult);
    return true;
  }

  // In zoomies, just touching the fire hurts it (no matter the facing direction)
  static void zoomiesContact(Object &obj, Data *data, const User::PlayerInfo &player)
  {
    if (!player.zoomies || data->hitCooldown > 0.0f) return;

    if (takeHit(obj, data, player, 1.0f, -1.0f, false)) data->hitCooldown = ZOOMIES_HIT_COOLDOWN;
  }

  // Player is not attacking
  static void attack0(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    zoomiesContact(obj, data, player);
  }

  // Punch
  static void attack1(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    zoomiesContact(obj, data, player);
    if (data->life <= 0.0f) return; // already put out

    takeHit(obj, data, player);
  }

  // Spill water, the damage comes from the water itself
  static void attack2(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    zoomiesContact(obj, data, player);
  }

  // Unused for now
  static void attack3(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    zoomiesContact(obj, data, player);
  }

  void init(Object& obj, Data *data)
  {
    if (data->startLife <= 0.0f) data->startLife = 2.0f;
    if (data->hitRange <= 0.0f) data->hitRange = 1.5f;
    if (data->damage <= 0.0f) data->damage = 1.0f;
    if (data->igniteRadius <= 0.0f) data->igniteRadius = 1.0f;

    data->life = data->startLife;
    data->hitCooldown = 0.0f;

    // Each fire waits a slightly different time between moves (+/- 50%)
    if (data->baseTimer <= 0.0f) data->baseTimer = 2.0f;
    data->baseTimer *= 1.0f + 0.5f * (random01() * 2.0f - 1.0f);
    data->timer = 0.0f;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (data->hitCooldown > 0.0f) data->hitCooldown -= deltaTime;

    User::runEnemyAI(obj, data, deltaTime, attack0, attack1, attack2, attack3);
    if (data->life <= 0.0f) return; // just got put out

    float waterDirX, waterDirZ;
    // Water puts out a small fire at once
    if (User::waterShotHits(obj, WATER_HIT_RADIUS, waterDirX, waterDirZ, true)) {
      putOut(obj, data);
      return;
    }

    // The player walks through the fire and catches fire
    float toPlayerX = obj.pos.x - gPlayerX;
    float toPlayerZ = obj.pos.z - gPlayerZ;
    if (gPlayerObj && toPlayerX * toPlayerX + toPlayerZ * toPlayerZ < data->igniteRadius * data->igniteRadius)
      gPlayerIgnite = true;

    setAnim(obj, 0); // 0 is idle

    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if (!cb) return;
    auto &body = cb->getBody();

    // Every few seconds, slide in a random direction
    if (data->timer >= 0.0f) {
      data->timer -= deltaTime;
    } else {
      data->moveVel = {
        (random01() * 2.0f - 1.0f) * 3.0f,
        0.0f,
        (random01() * 2.0f - 1.0f) * 3.0f,
      };
      data->timer = data->baseTimer;
    }

    // Friction slows the slide down
    data->moveVel = {
      data->moveVel.x * data->friction,
      data->moveVel.y * data->friction,
      data->moveVel.z * data->friction,
    };

    body.inputVelocity = data->moveVel;
    body.moveAndSlide(deltaTime);
  }
}
