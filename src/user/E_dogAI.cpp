#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/charBody.h"
#include "scene/components/animModel.h"
#include "E_AI.h"
#include "WaterSpill.h"
#include "E_dogAIData.h"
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

namespace P64::Script::CC5C799850628C1C
{
  P64_DATA_TYPE(User::E_dogAIData);

  constexpr float ROOM_SIZE = 10.0f;
  constexpr float ROOM_LIMIT = ROOM_SIZE * 0.5f - 0.5f;

  // Attaque
  constexpr int ATTACK_DAMAGE = 5;
  constexpr float ATTACK_RANGE = 2.6f; // Portée du coup
  constexpr float ENGAGE_RANGE = 2.4f; // Distance pour déclencher l'attaque après l'approche
  constexpr float ATTACK_ADVANCE_MULT = 0.65f; // Avance lentement vers le joueur en attaquant
  constexpr float ENGAGE_RECOVERY = 1.0f; // Cooldown avant de pouvoir ré-engager après un retour en roam
  constexpr int MAX_COMBO_CHAIN = 3; // Limite de sécurité pour les chiens très énergiques

  // Énergie
  constexpr float CHAIN_CHANCE_CHILL = 10.0f;
  constexpr float CHAIN_CHANCE_ENERGETIC = 65.0f;

  // Roam & Approche
  constexpr float ROAM_MIN_DIST = 1.5f;
  constexpr float ROAM_MAX_DIST = 3.5f;
  constexpr float ROAM_SPEED_MULT = 0.75f;
  constexpr float ROAM_STEP_TIMEOUT = 2.0f;
  constexpr float APPROACH_MAX_TIME = 3.7f; //Si le joueur fuit trop longtemps, repasse en roam

  // Mouvement & Réactions aux coups
  constexpr float TURN_SPEED = 7.0f;
  constexpr float BRAKE = 8.0f;
  constexpr float WATER_HIT_RADIUS = 0.8f;
  constexpr float HIT_COOLDOWN = 0.75f;
  constexpr float STUN_TIME = 0.3f;

  static float lerp(float a, float b, float t)
  {
    return a + (b - a) * t;
  }

  static float random01()
  {
    return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
  }

  static float clampf(float v, float lo, float hi)
  {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
  }

  static void turnToward(Object &obj, Data *data, float dirX, float dirZ, float deltaTime)
  {
    float diff = std::atan2(dirX, dirZ) - data->yaw;
    while (diff > 3.14159265f) diff -= 6.2831853f;
    while (diff < -3.14159265f) diff += 6.2831853f;

    float blend = TURN_SPEED * deltaTime;
    if (blend > 1.0f) blend = 1.0f;
    data->yaw += diff * blend;

    fm_quat_from_euler_zyx(&obj.rot, 0.0f, data->yaw, 0.0f);
  }

  static void steer(Coll::CharacterBody &body, float dirX, float dirZ, float speed, float accel, float deltaTime)
  {
    float blend = accel * deltaTime;
    if (blend > 1.0f) blend = 1.0f;

    body.inputVelocity.x += (dirX * speed - body.inputVelocity.x) * blend;
    body.inputVelocity.z += (dirZ * speed - body.inputVelocity.z) * blend;
  }

  static void moveToward(Object &obj, Data *data, Coll::CharacterBody &body,
                         float dirX, float dirZ, float speed, float deltaTime)
  {
    setAnim(obj, 3); // 3 is running
    steer(body, dirX, dirZ, speed, data->accel, deltaTime);
    turnToward(obj, data, dirX, dirZ, deltaTime);
  }

  static void slowDown(Coll::CharacterBody &body, float brake, float deltaTime)
  {
    float slow = 1.0f - brake * deltaTime;
    if (slow < 0.0f) slow = 0.0f;
    body.inputVelocity.x *= slow;
    body.inputVelocity.z *= slow;
  }

  // Choisit une position aléatoire autour du chien en restant dans les limites de la salle
  static void pickRoamTarget(Object &obj, Data *data)
  {
    float angle = random01() * 6.2831853f;
    float dist = lerp(ROAM_MIN_DIST, ROAM_MAX_DIST, random01());

    float tx = obj.pos.x + std::cos(angle) * dist;
    float tz = obj.pos.z + std::sin(angle) * dist;

    data->roamTargetX = clampf(tx, data->roomX - ROOM_LIMIT, data->roomX + ROOM_LIMIT);
    data->roamTargetZ = clampf(tz, data->roomZ - ROOM_LIMIT, data->roomZ + ROOM_LIMIT);
    data->roamStepTimer = ROAM_STEP_TIMEOUT;
  }

  // Réinitialise l'état pour repasser en roam (fin d'attaque ou combo cassé)
  static void enterRoam(Object &obj, Data *data, bool applyRecovery)
  {
    data->attacking = false;
    data->attackCooldown = 0.0f;
    data->attackImpactTimer = 0.0f;
    data->attackImpactPending = false;
    data->comboCount = 0;
    data->roaming = 0.0f;
    data->approachTimer = 0.0f;
    if (applyRecovery) {
      data->engageCooldown = ENGAGE_RECOVERY;
    }
    pickRoamTarget(obj, data);
  }

  static void applyHit(Object &obj, Data *data, float damageMult, float knockX, float knockZ)
  {
    data->life -= data->damage * gPlayerDamageFactor * damageMult;
    data->hitCooldown = HIT_COOLDOWN;
    data->stunTimer = STUN_TIME;
    if (data->life <= 0.0f) {
      gEnemyKills++; // gives the player some zoomies gauge
      float energy = (data->chainChance - CHAIN_CHANCE_CHILL) / (CHAIN_CHANCE_ENERGETIC - CHAIN_CHANCE_CHILL);
      if (energy < 0.0f) energy = 0.0f;
      if (energy > 1.0f) energy = 1.0f;

      // 35 (chill) until 43 (energetic)
      uint32_t score = 35 + (uint32_t)(energy * 5.0f + 0.5f);
      User::addScore(score);
      obj.remove();
      return;
    }

    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if (!cb) return;
    auto &body = cb->getBody();

    body.inputVelocity = {knockX * data->knockbackSpeed, 0.0f, knockZ * data->knockbackSpeed};
  }

  // Gestion des dégâts reçus par le chien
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

    float knockX = std::sin(player.yaw);
    float knockZ = std::cos(player.yaw);
    if (!checkCone && dist >= 0.001f) {
      knockX = toX / dist;
      knockZ = toZ / dist;
    }

    applyHit(obj, data, damageMult, knockX, knockZ);
  }

  // Fonctions publiques requises par User::runEnemyAI
  static void attack0(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
  }

  static void attack1(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    takeHit(obj, data, player);
  }

  static void attack2(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
  }

  static void attack3(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    float mult = 1.0f + (player.bounceCombo - 1) / 5.0f;

    takeHit(obj, data, player, mult, 1.5f, false);
  }

  void init(Object& obj, Data *data)
  {
    if (data->startLife <= 0.0f) data->startLife = 12.0f;
    if (data->hitRange <= 0.0f) data->hitRange = 3.0f;
    if (data->damage <= 0.0f) data->damage = 1.0f;
    if (data->knockbackSpeed <= 0.0f) data->knockbackSpeed = 2.5f;
    if (data->moveSpeed <= 0.0f) data->moveSpeed = 3.2f;
    if (data->accel <= 0.0f) data->accel = 3.0f;
    if (data->roamThreshold <= 0.0f) data->roamThreshold = 2.5f;
    if (data->attackThreshold <= 0.0f) data->attackThreshold = 0.85f;

    data->life = data->startLife;
    data->hitCooldown = 0.4f;
    data->attacking = false;
    data->attackStartCooldown = data->initialAttackDelay > 0.0f ? data->initialAttackDelay : 0.0f;
    data->roaming = 0.0f;
    data->approachTimer = 0.0f;
    data->attackCooldown = 0.0f;
    data->attackImpactTimer = 0.0f;
    data->attackImpactPending = false;
    data->engageCooldown = 0.0f;
    data->stunTimer = 0.0f;
    data->comboCount = 0;
    data->yaw = 0.0f;
    data->animAccum = 0.0f;

    if (data->maxEnergy <= 0.0f) data->maxEnergy = 1.0f;
    if (data->minEnergy > data->maxEnergy) data->minEnergy = data->maxEnergy;
    float energy = lerp(data->minEnergy, data->maxEnergy, random01());

    data->chainChance = lerp(CHAIN_CHANCE_CHILL, CHAIN_CHANCE_ENERGETIC, energy);

    // Centre de la salle (grille identique au chat)
    data->roomX = std::floor(obj.pos.x / ROOM_SIZE + 0.5f) * ROOM_SIZE;
    data->roomZ = std::floor(obj.pos.z / ROOM_SIZE + 0.5f) * ROOM_SIZE;

    pickRoamTarget(obj, data);
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (data->hitCooldown > 0.0f)    data->hitCooldown -= deltaTime;
    if (data->attackStartCooldown > 0.0f) data->attackStartCooldown -= deltaTime;
    if (data->engageCooldown > 0.0f) data->engageCooldown -= deltaTime;
    if (data->stunTimer > 0.0f)      data->stunTimer -= deltaTime;

    User::runEnemyAI(obj, data, deltaTime, attack0, attack1, attack2, attack3);
    if (data->life <= 0.0f) return;

    // Contrairement au chat, le chien tank ne fuit pas l'eau
    float waterDirX, waterDirZ;
    if (data->hitCooldown <= 0.0f && User::waterShotHits(obj, WATER_HIT_RADIUS, waterDirX, waterDirZ)) {
      applyHit(obj, data, 1.0f, waterDirX, waterDirZ);
      if (data->life <= 0.0f) return;
    }

    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if (!cb) return;
    auto &body = cb->getBody();

    float dx = gPlayerX - obj.pos.x;
    float dz = gPlayerZ - obj.pos.z;
    float dist = std::sqrt(dx * dx + dz * dz);
    if (dist < 0.001f) dist = 0.001f;

    float dirX = dx / dist;
    float dirZ = dz / dist;

    // État Stun (combo cassé ou coup reçu)
    if (data->stunTimer > 0.0f)
    {
      setAnim(obj, 4); // 4 is hit/stun
      slowDown(body, BRAKE, deltaTime);
    }
    else if (data->attacking)
    {
      if (data->attackImpactPending)
      {
        setAnim(obj, 2); // 2 is attacking
        slowDown(body, BRAKE, deltaTime);
        turnToward(obj, data, dirX, dirZ, deltaTime);
        data->attackImpactTimer -= deltaTime;

        if (data->attackImpactTimer <= 0.0f)
        {
          // Attaque le joueur
          if (dist <= ATTACK_RANGE) {
            gPlayerDamage += ATTACK_DAMAGE;
            User::addPlayerKnockback(obj, data->playerKnockbackSpeed);
          }

          data->attackImpactPending = false;
          // Si chien énergique, relancer une attaque (sinon passe en roam)
          bool canChain = (data->comboCount + 1) < MAX_COMBO_CHAIN;
          if (canChain && (std::rand() % 100) < data->chainChance) {
            data->comboCount++;
            data->attackCooldown = 0.0f; // Retour à [B]
          } else {
            // Passe en roam (attaque finie)
            enterRoam(obj, data, true);
          }
        }
      } else {
        // Se dirige lentement vers le joueur pendant la préparation de l'attaque
        if (dist > 1.3f) {
          moveToward(obj, data, body, dirX, dirZ, data->moveSpeed * ATTACK_ADVANCE_MULT, deltaTime);
        } else {
          slowDown(body, BRAKE, deltaTime);
          turnToward(obj, data, dirX, dirZ, deltaTime);
        }

        data->attackCooldown += deltaTime;

        if (data->attackCooldown > data->attackThreshold)
        {
          setAnim(obj, 2); // 2 is attacking
          data->attackImpactPending = true;
          data->attackImpactTimer = 0.75f;
        }
      }
    }
    // Roam & Approche
    else
    {
      if (data->attackStartCooldown > 0.0f || data->roaming <= data->roamThreshold)
      {
        // Choisit une position random autour de lui, y va et augmente le timer de roaming
        data->roaming += deltaTime;
        data->roamStepTimer -= deltaTime;

        float rdx = data->roamTargetX - obj.pos.x;
        float rdz = data->roamTargetZ - obj.pos.z;
        float rDist = std::sqrt(rdx * rdx + rdz * rdz);

        if (rDist < 0.6f || data->roamStepTimer <= 0.0f) {
          pickRoamTarget(obj, data);
        } else {
          moveToward(obj, data, body, rdx / rDist, rdz / rDist, data->moveSpeed * ROAM_SPEED_MULT, deltaTime);
        }
      }
      else
      {
        // Essaie de se rapprocher du joueur
        data->approachTimer += deltaTime;
        moveToward(obj, data, body, dirX, dirZ, data->moveSpeed, deltaTime);

        // Si assez proche du joueur et cooldown d'attaque vide, attaquer
        if (dist <= ENGAGE_RANGE && data->engageCooldown <= 0.0f)
        {
          data->attacking = true;
          data->attackCooldown = 0.0f;
          data->comboCount = 0;
          data->roaming = 0.0f;
          data->approachTimer = 0.0f;
        }
        // Si au contact mais cooldown non vide, ou si la poursuite dure trop longtemps -> retour en roam
        else if ((dist <= ENGAGE_RANGE && data->engageCooldown > 0.0f) || data->approachTimer > APPROACH_MAX_TIME)
        {
          enterRoam(obj, data, false);
        }
      }
    }

    // Limites de la salle
    float nextX = obj.pos.x + body.inputVelocity.x * deltaTime - data->roomX;
    float nextZ = obj.pos.z + body.inputVelocity.z * deltaTime - data->roomZ;

    if (std::fabs(nextX) > ROOM_LIMIT && nextX * body.inputVelocity.x > 0.0f) body.inputVelocity.x = 0.0f;
    if (std::fabs(nextZ) > ROOM_LIMIT && nextZ * body.inputVelocity.z > 0.0f) body.inputVelocity.z = 0.0f;

    body.moveAndSlide(deltaTime);
    stepAnim(obj, deltaTime, 60.0f * getAnimRateMultiplier(getRoomEnemyCount()), &data->animAccum);
  }

  // Évite que les ennemis se chevauchent
  void onCollision(Object& obj, Data *data, const Coll::CollEvent& event)
  {
    if (!event.hitCollider || event.otherObject == gPlayerObj) return;

    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if (!cb) return;
    auto &body = cb->getBody();

    float dx = obj.pos.x - event.otherObject->pos.x;
    float dz = obj.pos.z - event.otherObject->pos.z;
    float dist = std::sqrt(dx * dx + dz * dz);
    if (dist < 0.001f) {
      dx = (obj.id < event.otherObject->id) ? 1.0f : -1.0f;
      dz = 0.0f;
      dist = 1.0f;
    }
    dx /= dist;
    dz /= dist;

    constexpr float PUSH_SPEED = 2.5f;
    float away = body.inputVelocity.x * dx + body.inputVelocity.z * dz;
    if (away < PUSH_SPEED) {
      body.inputVelocity.x += dx * (PUSH_SPEED - away);
      body.inputVelocity.z += dz * (PUSH_SPEED - away);
    }
  }
}
