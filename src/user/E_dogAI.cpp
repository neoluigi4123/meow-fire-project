#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/charBody.h"
#include "scene/components/animModel.h"
#include "E_AI.h"
#include "E_dogAIData.h"
#include <cmath>
#include <cstdlib>

static inline void setAnim(P64::Object &obj, int16_t idx)
{
  if (auto *anim = obj.getComponent<P64::Comp::AnimModel>()) {
    if (anim->getMainAnim() != anim->getAnim(idx)) anim->setMainAnim(idx);
  }
}


namespace P64::Script::CC5C799850628C1C
{
  P64_DATA_TYPE(User::E_dogAIData);

  constexpr float ROOM_SIZE = 10.0f;
  constexpr float ROOM_LIMIT = ROOM_SIZE * 0.5f - 0.5f;

  // Attaque (Tank : coup lourd, avance lente)
  constexpr int ATTACK_DAMAGE = 2;
  constexpr float ATTACK_RANGE = 2.6f;       // Portée du coup
  constexpr float ENGAGE_RANGE = 2.4f;       // Distance pour déclencher l'attaque après l'approche
  constexpr float ATTACK_ADVANCE_MULT = 0.65f; // Avance lentement vers le joueur en attaquant
  constexpr float ENGAGE_RECOVERY = 1.0f;    // Cooldown avant de pouvoir ré-engager après un retour en roam
  constexpr int MAX_COMBO_CHAIN = 3;         // Limite de sécurité pour les chiens très énergiques

  // Énergie : chance de relancer une attaque après avoir frappé
  constexpr float CHAIN_CHANCE_CHILL = 10.0f;
  constexpr float CHAIN_CHANCE_ENERGETIC = 65.0f;

  // Roam & Approche
  constexpr float ROAM_MIN_DIST = 1.5f;
  constexpr float ROAM_MAX_DIST = 3.5f;
  constexpr float ROAM_SPEED_MULT = 0.75f;
  constexpr float ROAM_STEP_TIMEOUT = 2.0f;
  constexpr float APPROACH_MAX_TIME = 3.0f;  // Si le joueur fuit trop longtemps, repasse en roam

  // Mouvement & Réactions aux coups
  constexpr float TURN_SPEED = 7.0f;         // Rotation plus lourde que le chat
  constexpr float BRAKE = 8.0f;
  constexpr float HIT_COOLDOWN = 0.55f;
  constexpr float STUN_TIME = 0.5f;          // Stun franc quand le joueur casse le combo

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
    setAnim(obj, 3); // 3 = course / marche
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
    data->comboCount = 0;
    data->roaming = 0.0f;
    data->approachTimer = 0.0f;
    if (applyRecovery) {
      data->engageCooldown = ENGAGE_RECOVERY;
    }
    pickRoamTarget(obj, data);
  }

  // Gestion des dégâts reçus par le chien
  static void takeHit(Object &obj, Data *data, const User::PlayerInfo &player)
  {
    if (data->hitCooldown > 0.0f) return;

    float toX = obj.pos.x - player.pos.x;
    float toZ = obj.pos.z - player.pos.z;
    float dist = std::sqrt(toX * toX + toZ * toZ);
    if (dist > data->hitRange) return;

    if (dist >= 0.001f) {
      float dot = (std::sin(player.yaw) * toX + std::cos(player.yaw) * toZ) / dist;
      if (dot < 0.55f) return;
    }

    data->life -= data->damage;
    data->hitCooldown = HIT_COOLDOWN;

    if (data->life <= 0.0f) {
      obj.remove();
      return;
    }

    // Workflow [J] : Si le joueur l'attaque pendant son combo/attaque, casser le combo -> Stun
    if (data->attacking) {
      enterRoam(obj, data, true);
      data->stunTimer = STUN_TIME;
    } else {
      // S'il ne faisait que roamer, léger sursaut sans interrompre longtemps
      data->stunTimer = STUN_TIME * 0.4f;
    }

    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if (!cb) return;
    auto &body = cb->getBody();

    // Recul réduit (tank)
    body.inputVelocity = {
      std::sin(player.yaw) * data->knockbackSpeed,
      0.0f,
      std::cos(player.yaw) * data->knockbackSpeed
    };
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
    // Contrairement au chat, le chien tank ne fuit pas l'eau
    takeHit(obj, data, player);
  }

  static void attack3(Object &obj, Data *data, const User::PlayerInfo &player, float deltaTime)
  {
    takeHit(obj, data, player);
  }

  void init(Object& obj, Data *data)
  {
    if (data->startLife <= 0.0f)       data->startLife = 12.0f;
    if (data->hitRange <= 0.0f)        data->hitRange = 3.0f;
    if (data->damage <= 0.0f)          data->damage = 1.0f;
    if (data->knockbackSpeed <= 0.0f)  data->knockbackSpeed = 2.5f;
    if (data->moveSpeed <= 0.0f)       data->moveSpeed = 3.2f;
    if (data->accel <= 0.0f)           data->accel = 3.0f;
    if (data->roamThreshold <= 0.0f)   data->roamThreshold = 2.5f;
    if (data->attackThreshold <= 0.0f) data->attackThreshold = 0.85f;

    data->life = data->startLife;
    data->hitCooldown = 0.4f;
    data->attacking = false;
    data->roaming = 0.0f;
    data->approachTimer = 0.0f;
    data->attackCooldown = 0.0f;
    data->engageCooldown = 0.0f;
    data->stunTimer = 0.0f;
    data->comboCount = 0;
    data->yaw = 0.0f;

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
    if (data->engageCooldown > 0.0f) data->engageCooldown -= deltaTime;
    if (data->stunTimer > 0.0f)      data->stunTimer -= deltaTime;

    User::runEnemyAI(obj, data, deltaTime, attack0, attack1, attack2, attack3);
    if (data->life <= 0.0f) return;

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
      setAnim(obj, 4); // 4 = hit / stun
      slowDown(body, BRAKE, deltaTime);
    }
    // [A -> Yes] En train d'attaquer ?
    else if (data->attacking)
    {
      // [B] Se dirige lentement vers le joueur pendant la préparation de l'attaque
      if (dist > 1.3f) {
        moveToward(obj, data, body, dirX, dirZ, data->moveSpeed * ATTACK_ADVANCE_MULT, deltaTime);
      } else {
        slowDown(body, BRAKE, deltaTime);
        turnToward(obj, data, dirX, dirZ, deltaTime);
      }

      data->attackCooldown += deltaTime;

      // [H] data->attackCooldown > data->attackThreshold
      if (data->attackCooldown > data->attackThreshold)
      {
        // [I] Attaque le joueur
        setAnim(obj, 2); // 2 = attaque
        if (dist <= ATTACK_RANGE) {
          gPlayerDamage += ATTACK_DAMAGE;
        }

        // [K] Si chien énergique, relancer une attaque (sinon [R] passe en roam)
        bool canChain = (data->comboCount + 1) < MAX_COMBO_CHAIN;
        if (canChain && (std::rand() % 100) < data->chainChance) {
          data->comboCount++;
          data->attackCooldown = 0.0f; // Retour à [B]
        } else {
          // [R] Passe en roam (attaque finie)
          enterRoam(obj, data, true);
        }
      }
    }
    // [A -> No] Roam & Approche
    else
    {
      // [E] Roaming > Data->RoamThreshold ?
      if (data->roaming <= data->roamThreshold)
      {
        // [C / D] Choisit une position random autour de lui, y va et augmente le timer de roaming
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
        // [G] Essaie de se rapprocher du joueur
        data->approachTimer += deltaTime;
        moveToward(obj, data, body, dirX, dirZ, data->moveSpeed, deltaTime);

        // [Z] Si assez proche du joueur et cooldown d'attaque vide, attaquer
        if (dist <= ENGAGE_RANGE && data->engageCooldown <= 0.0f)
        {
          // Passage à [B]
          data->attacking = true;
          data->attackCooldown = 0.0f;
          data->comboCount = 0;
          data->roaming = 0.0f;
          data->approachTimer = 0.0f;
        }
        // Si au contact mais cooldown non vide, ou si la poursuite dure trop longtemps -> retour en roam [C]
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