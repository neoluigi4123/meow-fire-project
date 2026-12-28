#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/charBody.h"
#include "scene/components/animModel.h"
#include "E_AI.h"
#include "WaterSpill.h"
#include "E_catAIData.h"
#include "GameManagerData.h"
#include "levelHandlerData.h"
#include <cmath>
#include <cstdlib>

static inline float getAnimRateMultiplier(int enemyCount)
{
  if (enemyCount <= 1) return 1.0f;
  return 0.05f + 38.0f / (23 * enemyCount * enemyCount - 17 * enemyCount + 34);
}

static inline int getRoomEnemyCount()
{
  const auto *room = P64::User::gCurrentRoomData;
  if (!room) return 1;

  int count = 0;
  for (uint8_t i = 0; i < room->enemyCount; ++i) {
    if (room->aliveMask & (1u << i)) ++count;
  }
  return count;
}

static inline void setAnim(P64::Object &obj, int16_t idx)
{
  if (auto *anim = obj.getComponent<P64::Comp::AnimModel>()) {
    if (anim->getMainAnim() != anim->getAnim(idx)) {
      anim->setMainAnim(idx);
      if (auto *mainAnim = anim->getMainAnim()) {
        t3d_anim_set_playing(mainAnim, true);
        t3d_anim_update(mainAnim, 0.0f);
      }
    }
  }
}

static inline void stepAnim(P64::Object &obj, float dt = 0.0f, float targetFps = 0.0f, float *accum = nullptr)
{
  auto *anim = obj.getComponent<P64::Comp::AnimModel>();
  if (!anim) return;

  T3DAnim *mainAnim = anim->getMainAnim();
  if (!mainAnim) return;

  if (targetFps <= 0.0f || !accum) {
    t3d_anim_set_playing(mainAnim, true);
    if (accum) *accum = 0.0f;
    return;
  }

  float step = 1.0f / targetFps;
  *accum += dt;
  if (*accum >= step) {
    float advance = floorf(*accum / step) * step;
    *accum -= advance;
    t3d_anim_set_playing(mainAnim, true);
    t3d_anim_update(mainAnim, advance);
  }
  t3d_anim_set_playing(mainAnim, false);
}

namespace P64::Script::CE143AA179F014DE
{
  P64_DATA_TYPE(User::E_catAIData);

  constexpr float ROOM_SIZE = 10.0f; // same as in Generator.cpp
  constexpr float ROOM_LIMIT = ROOM_SIZE * 0.5f - 0.5f; // how far from the room center the cat can go

  // Attack
  constexpr int ATTACK_DAMAGE = 3; // life the player loses per hit
  constexpr float ATTACK_RANGE = 2.5f; // the cat can hit the player from this distance
  constexpr int BURST_HITS = 3; // hits in one burst
  constexpr float BURST_HIT_DELAY = 0.3f; // seconds between two hits of a burst
  constexpr float BURST_PAUSE = 0.6f; // seconds between two bursts
  constexpr float DASH_SPEED = 12.0f; // speed when running to the player to attack
  constexpr float DASH_ACCEL = 12.0f;
  constexpr float DASH_BRAKE = 20.0f; // how hard it stops once next to the player
  constexpr float HIT_ANGER = 0.5f; // each hit taken skips this much of the wait before attacking (0.5 = half)

  // each cat gets a random energy between 0 (chill) and 1 (energetic).
  // Every value below goes from CHILL to ENERGETIC depending on it
  constexpr float ATTACK_WAIT_CHILL = 2.0f; // seconds of wandering before attacking
  constexpr float ATTACK_WAIT_ENERGETIC = 0.6f;
  constexpr float WANDER_DIST_CHILL = 4.5f; // distance kept from the player while wandering
  constexpr float WANDER_DIST_ENERGETIC = 3.0f;
  constexpr float BURST_CHANCE_CHILL = 10.0f; // % chance to start another burst after one ends
  constexpr float BURST_CHANCE_ENERGETIC = 70.0f;

  constexpr float TURN_SPEED = 12.0f;
  constexpr float BRAKE = 6.0f; // how hard it normally stops
  constexpr float CIRCLE_SPEED = 0.6f; // part of the move speed used when circling around the player

  // Flee tuning
  constexpr float FLEE_LIFE = 0.4f; // flees when hit with less than 40% of its life left
  constexpr float FLEE_TIME = 2.5f; // seconds
  constexpr float FLEE_DIST = 2.5f; // backs off when the player is closer than this
  constexpr float CORNERED_TIME = 0.4f; // seconds stuck near the player before fighting back

  constexpr float WATER_HIT_RADIUS = 0.6f;
  constexpr float HIT_COOLDOWN = 0.7f; // seconds without taking damage after a hit
  constexpr float STUN_TIME = 0.2f; // seconds without moving or attacking after a hit

  static float lerp(float a, float b, float t)
  {
    return a + (b - a) * t;
  }

  static float random01()
  {
    return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
  }

  // Smoothly rotates the cat to face a direction
  static void turnToward(Object &obj, Data *data, float dirX, float dirZ, float deltaTime)
  {
    // Shortest way around, so it never turns more than half a circle
    float diff = std::atan2(dirX, dirZ) - data->yaw;
    while (diff > 3.14159265f) diff -= 6.2831853f;
    while (diff < -3.14159265f) diff += 6.2831853f;

    float blend = TURN_SPEED * deltaTime;
    if (blend > 1.0f) blend = 1.0f;
    data->yaw = lerp(data->yaw, data->yaw + diff, blend);

    fm_quat_from_euler_zyx(&obj.rot, 0.0f, data->yaw, 0.0f);
  }

  // Speeds up toward a direction (dirX/dirZ must be normalized), without turning
  static void steer(Coll::CharacterBody &body, float dirX, float dirZ, float speed, float accel, float deltaTime)
  {
    float blend = accel * deltaTime;
    if (blend > 1.0f) blend = 1.0f;

    body.inputVelocity.x += (dirX * speed - body.inputVelocity.x) * blend;
    body.inputVelocity.z += (dirZ * speed - body.inputVelocity.z) * blend;
  }

  // Moves at normal speed and turns to face that direction
  static void moveToward(Object &obj, Data *data, Coll::CharacterBody &body, float dirX, float dirZ, float deltaTime)
  {
    setAnim(obj, 0); // 0 is running
    steer(body, dirX, dirZ, data->moveSpeed, data->accel, deltaTime);
    turnToward(obj, data, dirX, dirZ, deltaTime);
  }

  // inputVelocity is kept between frames, so slow it down or the cat never stops
  static void slowDown(Coll::CharacterBody &body, float brake, float deltaTime)
  {
    float slow = 1.0f - brake * deltaTime;
    if (slow < 0.0f) slow = 0.0f;
    body.inputVelocity.x *= slow;
    body.inputVelocity.z *= slow;
  }

  static void applyHit(Object &obj, Data *data, float damageMult, float knockX, float knockZ)
  {
    data->life -= data->damage * gPlayerDamageFactor * damageMult;
    data->hitCooldown = HIT_COOLDOWN;
    data->stunTimer = STUN_TIME;
    if (data->life <= 0.0f) {
      gEnemyKills++; // gives the player some zoomies gauge

      float energy = (data->burstChance - BURST_CHANCE_CHILL) / (BURST_CHANCE_ENERGETIC - BURST_CHANCE_CHILL);
      if (energy < 0.0f) energy = 0.0f;
      if (energy > 1.0f) energy = 1.0f;

      // 20 (chill) until 25 (energetic)
      uint32_t score = 20 + (uint32_t)(energy * 5.0f + 0.5f);
      User::addScore(score);
      obj.remove();
      return;
    }

    // Hurt too much: stop attacking and run away
    if (data->life <= data->startLife * FLEE_LIFE) {
      data->attacking = 0;
      data->fleeTimer = FLEE_TIME;
      data->wanderingTimer = 0.0f;
    }
    // Otherwise it gets angry and attacks sooner
    else if (!data->attacking) {
      data->wanderingTimer += data->attackWait * HIT_ANGER;
    }

    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if (!cb) return;
    auto &body = cb->getBody();

    body.inputVelocity = {knockX * data->knockbackSpeed, 0.0f, knockZ * data->knockbackSpeed};
  }

  // Damages the cat if it is in range and in front of the player
  static void takeHit(Object &obj, Data *data, const User::PlayerInfo &player, float damageMult = 1.0f, float maxRange = -1.0f, bool checkCone = true)
  {
    if (data->hitCooldown > 0.0f) return;

    float range = (maxRange > 0.0f) ? maxRange : data->hitRange;
    float toX = obj.pos.x - player.pos.x;
    float toZ = obj.pos.z - player.pos.z;
    float dist = std::sqrt(toX * toX + toZ * toZ);
    if (dist > range) return;

    if (checkCone && dist >= 0.001f) {
      float dot = (std::sin(player.yaw) * toX + std::cos(player.yaw) * toZ) / dist;
      if (dot < 0.55f) return;
    }

    // Knockback away from player if not using player.yaw cone (better for side-bounces)
    float knockX = std::sin(player.yaw);
    float knockZ = std::cos(player.yaw);
    if (!checkCone && dist >= 0.001f) {
      knockX = toX / dist;
      knockZ = toZ / dist;
    }

    applyHit(obj, data, damageMult, knockX, knockZ);
  }

  // Player is not attacking
  static void attack0(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
  }

  // Punch
  static void attack1(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    takeHit(obj, data, player);
  }

  // Spill water, the damage comes from the water itself
  static void attack2(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
  }

  // Bounce
  static void attack3(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
  float mult = 1.0f + (player.bounceCombo - 1) / 5.0f;

  takeHit(obj, data, player, mult, 1.5f, false);
  }

  void init(Object& obj, Data *data)
  {
    if (data->startLife <= 0.0f) data->startLife = 5.0f;
    if (data->hitRange <= 0.0f)  data->hitRange = 3.0f;
    if (data->damage <= 0.0f)    data->damage = 1.0f;
    if (data->knockbackSpeed <= 0.0f) data->knockbackSpeed = 8.0f;
    if (data->moveSpeed <= 0.0f) data->moveSpeed = 6.5f;
    if (data->accel <= 0.0f)     data->accel = 4.0f;

    data->life = data->startLife;
    data->hitCooldown = 0.4f;
    data->attacking = 0;
    data->attackStartCooldown = data->initialAttackDelay > 0.0f ? data->initialAttackDelay : 0.0f;
    data->attackCooldown = 0.0f;
    data->burstLeft = 0;
    data->fleeTimer = 0.0f;
    data->wanderingTimer = 0.0f;
    data->yaw = 0.0f;
    data->stunTimer = 0.0f;
    data->corneredTimer = 0.0f;

    // Pick this cat's personality inside the range set in the editor
    if (data->maxEnergy <= 0.0f) data->maxEnergy = 1.0f;
    if (data->minEnergy > data->maxEnergy) data->minEnergy = data->maxEnergy;
    float energy = lerp(data->minEnergy, data->maxEnergy, random01());

    data->circleDir = (std::rand() % 2) ? 1.0f : -1.0f;
    data->circleTimer = 1.0f + random01() * 1.5f;

    data->attackWait = lerp(ATTACK_WAIT_CHILL, ATTACK_WAIT_ENERGETIC, energy);
    data->wanderDist = lerp(WANDER_DIST_CHILL, WANDER_DIST_ENERGETIC, energy);
    data->burstChance = lerp(BURST_CHANCE_CHILL, BURST_CHANCE_ENERGETIC, energy);

    // Rooms are on a grid, so the center of our room is the closest grid point to the spawn position
    data->roomX = std::floor(obj.pos.x / ROOM_SIZE + 0.5f) * ROOM_SIZE;
    data->roomZ = std::floor(obj.pos.z / ROOM_SIZE + 0.5f) * ROOM_SIZE;

    data->animAccum = 0.0f;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (data->hitCooldown > 0.0f) data->hitCooldown -= deltaTime;
    if (data->attackCooldown > 0.0f) data->attackCooldown -= deltaTime;
    if (data->attackStartCooldown > 0.0f) data->attackStartCooldown -= deltaTime;
    if (data->fleeTimer > 0.0f) data->fleeTimer -= deltaTime;
    if (data->stunTimer > 0.0f) data->stunTimer -= deltaTime;

    User::runEnemyAI(obj, data, deltaTime, attack0, attack1, attack2, attack3);
    if (data->life <= 0.0f) return; // just got killed

    float waterDirX, waterDirZ;
    if (data->hitCooldown <= 0.0f && User::waterShotHits(obj, WATER_HIT_RADIUS, waterDirX, waterDirZ)) {
      applyHit(obj, data, 1.0f, waterDirX, waterDirZ);
      if (data->life <= 0.0f) return;
      // Cat starts to flee since it doesn't like water
      data->fleeTimer = FLEE_TIME;
    }

    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if(!cb) return;
    auto &body = cb->getBody();

    float dx = gPlayerX - obj.pos.x;
    float dz = gPlayerZ - obj.pos.z;
    float dist = std::sqrt(dx * dx + dz * dz);
    if (dist < 0.001f) dist = 0.001f;

    // Direction to the player
    float dirX = dx / dist;
    float dirZ = dz / dist;

    bool stunned = data->stunTimer > 0.0f;
    bool canChangeMode = data->attackStartCooldown <= 0.0f;
    bool fleeing = !stunned && canChangeMode && (data->fleeTimer > 0.0f || (dist < FLEE_DIST && !data->attacking));

    bool circling = false;

    if (stunned)
    // Just got hit -> only slide back from the knockback
    {
      setAnim(obj, 1); // 1 is jumping
      slowDown(body, BRAKE, deltaTime);
    }
    else if (fleeing)
    // Hurt too much, or player's too close and we're not attacking -> get far from player
    {
      moveToward(obj, data, body, -dirX, -dirZ, deltaTime);
    }
    else if (data->attacking)
    // Dash next to the player, then hit in bursts
    {
      if (dist > 2.0f) steer(body, dirX, dirZ, DASH_SPEED, DASH_ACCEL, deltaTime);
      else slowDown(body, DASH_BRAKE, deltaTime);
      turnToward(obj, data, dirX, dirZ, deltaTime);

      if (dist < ATTACK_RANGE && data->attackCooldown <= 0.0f)
      {
        gPlayerDamage += ATTACK_DAMAGE;
        User::addPlayerKnockback(obj, data->playerKnockbackSpeed);
        data->burstLeft--;
        data->attackCooldown = BURST_HIT_DELAY;
        setAnim(obj, 2); // 2 is punching

        if (data->burstLeft <= 0)
        {
          // Burst is over: randomly go for another one, or go back to wandering
          if (std::rand() % 100 < data->burstChance) {
            data->burstLeft = BURST_HITS;
            data->attackCooldown = BURST_PAUSE;
          } else {
            data->attacking = 0;
          }
        }
      }
    }
    else
    {
      // Cat is far from player -> try to get closer, but not too close
      float tooFar = dist - data->wanderDist;
      if (tooFar > 1.0f) {
        moveToward(obj, data, body, dirX, dirZ, deltaTime);
      } else {
        // Circle around the player while facing it, correcting the distance on the way
        circling = true;
        if (tooFar < -1.0f) tooFar = -1.0f;
        float moveX = -dirZ * data->circleDir + dirX * tooFar;
        float moveZ = dirX * data->circleDir + dirZ * tooFar;
        float moveLen = std::sqrt(moveX * moveX + moveZ * moveZ);

        steer(body, moveX / moveLen, moveZ / moveLen, data->moveSpeed * CIRCLE_SPEED, data->accel, deltaTime);
        turnToward(obj, data, dirX, dirZ, deltaTime);
      }
    }

    // Cat wants to hit after some time, even if the player stays close. Not when badly hurt
    if (!stunned && !data->attacking && data->fleeTimer <= 0.0f)
    {
      data->wanderingTimer += deltaTime;
      if (canChangeMode && data->wanderingTimer > data->attackWait)
      {
        data->wanderingTimer = 0.0f;
        data->attacking = 1;
        data->burstLeft = BURST_HITS;
      }
    }

    // Case where the ennemy is going out of bounds (outside the room):
    float nextX = obj.pos.x + body.inputVelocity.x * deltaTime - data->roomX;
    float nextZ = obj.pos.z + body.inputVelocity.z * deltaTime - data->roomZ;

    if (std::fabs(nextX) > ROOM_LIMIT && nextX * body.inputVelocity.x > 0.0f) body.inputVelocity.x = 0.0f;
    if (std::fabs(nextZ) > ROOM_LIMIT && nextZ * body.inputVelocity.z > 0.0f) body.inputVelocity.z = 0.0f;

    // Update physics
    fm_vec3_t prevPos = obj.pos;
    body.moveAndSlide(deltaTime);

    // trying to flee from a close player but barely moving -> fight back
    if (!stunned)
    {
      float movedX = obj.pos.x - prevPos.x;
      float movedZ = obj.pos.z - prevPos.z;
      float moved = std::sqrt(movedX * movedX + movedZ * movedZ);
      bool stuck = moved < data->moveSpeed * 0.3f * deltaTime;

      if (fleeing && stuck && dist < FLEE_DIST) data->corneredTimer += deltaTime;
      else data->corneredTimer = 0.0f;

      // Change circling direction from time to time, or quickly when something is in the way
      if (circling)
      {
        data->circleTimer -= stuck ? deltaTime * 4.0f : deltaTime;
        if (data->circleTimer <= 0.0f)
        {
          data->circleDir = -data->circleDir;
          data->circleTimer = 1.0f + random01() * 1.5f;
        }
      }

      if (canChangeMode && data->corneredTimer > CORNERED_TIME)
      {
        data->corneredTimer = 0.0f;
        data->fleeTimer = 0.0f;
        data->attacking = 1;
        data->burstLeft = BURST_HITS;
      }
    }

    stepAnim(obj, deltaTime, 60.0f * getAnimRateMultiplier(getRoomEnemyCount()), &data->animAccum);
  }

  // Pushes cats apart when they overlap each other (or any other enemy)
  void onCollision(Object& obj, Data *data, const Coll::CollEvent& event)
  {
    // Walls are handled by moveAndSlide, the player gets knocked back in Character.cpp
    if (!event.hitCollider || event.otherObject == gPlayerObj) return;

    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if (!cb) return;
    auto &body = cb->getBody();
    float dx = obj.pos.x - event.otherObject->pos.x;
    float dz = obj.pos.z - event.otherObject->pos.z;
    float dist = std::sqrt(dx * dx + dz * dz);
    if (dist < 0.001f) {
      // Exactly on top of each other: the ids differ, so each one picks an opposite side
      dx = (obj.id < event.otherObject->id) ? 1.0f : -1.0f;
      dz = 0.0f;
      dist = 1.0f;
    }
    dx /= dist;
    dz /= dist;

    // Make sure we move away at this speed at least
    constexpr float PUSH_SPEED = 3.0f;
    float away = body.inputVelocity.x * dx + body.inputVelocity.z * dz;
    if (away < PUSH_SPEED) {
      body.inputVelocity.x += dx * (PUSH_SPEED - away);
      body.inputVelocity.z += dz * (PUSH_SPEED - away);
    }
  }
}
