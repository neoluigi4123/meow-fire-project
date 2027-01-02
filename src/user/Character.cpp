#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/charBody.h"
#include <t3d/t3dmodel.h>
#include <t3d/t3danim.h>
#include "assets/assetManager.h"
#include "lib/matrixManager.h"
#include "renderer/drawLayer.h"
#include "renderer/material.h"
#include "scene/object.h"
#include "script/scriptTable.h"
#define private public
#include "scene/components/animModel.h"
#undef private
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include "renderer/renderScale.h"
#include "CharacterData.h"
#include "PropData.h"
#include "levelHandlerData.h"
#include "GameManagerData.h"
#include "WaterSpill.h"
#include "Sfx.h"

static inline float wrapAngle(float a)
{
  while (a >  3.14159265f) a -= 6.2831853f;
  while (a < -3.14159265f) a += 6.2831853f;
  return a;
}

static bool findAimAssistTarget(
  P64::Object& player,
  float refYaw,
  float maxRange,
  float maxHalfAngle,
  float angleWeight,
  float distWeight,
  bool includeFires,
  float& outTargetYaw,
  float& outDist)
{
  auto& scene = player.getScene();
  float maxRangeSq = maxRange * maxRange;
  float bestProxScore = 1e9f;
  bool found = false;

  auto evaluateCandidate = [&](P64::Object* enemy)
  {
    if (!enemy) return;
    if (std::fabs(enemy->pos.y - player.pos.y) > 1.5f) return;

    float dx = enemy->pos.x - player.pos.x;
    float dz = enemy->pos.z - player.pos.z;
    float distSq = dx * dx + dz * dz;
    if (distSq > maxRangeSq || distSq < 0.0001f) return;

    float targetYaw = atan2f(dx, dz);
    float absAngle = std::fabs(wrapAngle(targetYaw - refYaw));
    if (absAngle > maxHalfAngle) return;

    float dist = std::sqrt(distSq);
    float proxScore = (absAngle / 3.14159265f) * angleWeight + (dist / maxRange) * distWeight;

    if (proxScore < bestProxScore)
    {
      bestProxScore = proxScore;
      outTargetYaw = targetYaw;
      outDist = dist;
      found = true;
    }
  };

  if (const auto* room = P64::User::gCurrentRoomData)
  {
    for (uint8_t i = 0; i < room->enemyCount; ++i)
    {
      if (room->enemyIds[i] == 0) continue;
      if (!includeFires && room->enemyTypes[i] == 0) continue; // 0 = ENEMY_SMALL_FIRE

      evaluateCandidate(scene.getObjectById(room->enemyIds[i]));
    }
  }

  if (includeFires && P64::User::gCurrentBossId != 0)
  {
    evaluateCandidate(scene.getObjectById(P64::User::gCurrentBossId));
  }

  return found;
}

static float attackAnimTimer = 0.0f;

// Perk value: baseline * multiplier^level, clamped between min and max
static float perkValue(int32_t level, float base, float mult, float minV, float maxV)
{
  float v = base;
  for (int32_t i = 0; i < level; ++i) v *= mult;
  if (v < minV) v = minV;
  if (v > maxV) v = maxV;
  return v;
}

static float springStep(float current, float target, float &vel, float stiffness, float damping, float dt)
// This calculate per step the change of value to respect bouncy/spring like physics for proper squash n streeeeetch
{
  vel += (target - current) * stiffness * dt;
  float damp = 1.0f - damping * dt;
  if (damp < 0.0f) damp = 0.0f;
  vel *= damp;
  return current + vel * dt;
}

static inline int sign(float v, float deadzone = 0.0f)
{
  if (v > deadzone) return 1;
  if (v < -deadzone) return -1;
  return 0;
}

static constexpr int16_t ANIM_RUNNING = 0;
static constexpr int16_t ANIM_JUMP = 1;
static constexpr int16_t ANIM_PUNCH = 2;
static constexpr int16_t ANIM_IDLE = 3;
static constexpr int16_t ANIM_SCARED = 4;

static inline void setAnim(P64::Object &obj, int16_t idx)
{
  if (auto *anim = obj.getComponent<P64::Comp::AnimModel>()) {
    if (anim->getMainAnim() != anim->getAnim(idx)) anim->setMainAnim(idx);
  }
}

static inline void playAnimFromStart(P64::Object &obj, int16_t idx)
{
  if (auto *anim = obj.getComponent<P64::Comp::AnimModel>())
  {
    anim->setMainAnim(idx);
    if (T3DAnim *a = anim->getAnim(idx))
    {
      t3d_anim_set_time(a, 0.0f);
      t3d_anim_set_playing(a, true);
    }
  }
}

namespace P64::User
{
  static constexpr int VISIBLE_TRAILS = 2;
  static constexpr int TRAIL_SLOTS = VISIBLE_TRAILS + 2;
  static constexpr float TRAIL_SAMPLE_TIME = 0.1f;
  static constexpr float TRAIL_FADE_SPEED = 4.0f;
  static constexpr float TRAIL_SCALE_BOOST = 1.04f;
  static constexpr bool TRAIL_SHADED_VOLUME = false;

  struct ZoomiesTrailState
  {
    T3DMat4FP* uncachedMats = nullptr;
    int boneCount = 0;
    int strideMats = 0;
    int head = 0;
    float sampleTimer = TRAIL_SAMPLE_TIME;
    float huePhase = 0.0f;
    float life[TRAIL_SLOTS]{};

    T3DMat4FP* worldMat(int slot) const {
      return uncachedMats + slot * strideMats;
    }

    T3DMat4FP* boneMats(int slot) const {
      return uncachedMats + slot * strideMats + 1;
    }
  };
}

static P64::User::ZoomiesTrailState* gZoomiesTrail = nullptr;

static void destroyZoomiesTrail()
{
  if (!gZoomiesTrail) return;
  if (gZoomiesTrail->uncachedMats) free_uncached(gZoomiesTrail->uncachedMats);
  delete gZoomiesTrail;
  gZoomiesTrail = nullptr;
}

static P64::User::ZoomiesTrailState* ensureTrailInit(P64::Object& obj)
{
  if (gZoomiesTrail) return gZoomiesTrail;

  auto* anim = obj.getComponent<P64::Comp::AnimModel>();
  if (!anim || !anim->skelMain.skeletonRef || anim->skelMain.skeletonRef->boneCount == 0) return nullptr;

  auto* state = new P64::User::ZoomiesTrailState();
  state->boneCount = anim->skelMain.skeletonRef->boneCount;
  state->strideMats = 1 + state->boneCount;

  const size_t totalBytes = static_cast<size_t>(P64::User::TRAIL_SLOTS)
    * static_cast<size_t>(state->strideMats) * sizeof(T3DMat4FP);
  state->uncachedMats = static_cast<T3DMat4FP*>(malloc_uncached_aligned(16, totalBytes));
  if (!state->uncachedMats) {
    debugf("If you read this, the code failed to allocate uncached pose matrices.\n");
    delete state;
    return nullptr;
  }

  gZoomiesTrail = state;
  return state;
}

static color_t trailNeonHue(float h, uint8_t alpha)
{
  h -= floorf(h);
  const float x = (1.0f - fabsf(fmodf(h * 6.0f, 2.0f) - 1.0f)) * 255.0f;
  const uint8_t cx = static_cast<uint8_t>(x);
  switch (static_cast<int>(h * 6.0f)) {
    case 0:  return RGBA32(255, cx,  0,   alpha);
    case 1:  return RGBA32(cx,  255, 0,   alpha);
    case 2:  return RGBA32(0,   255, cx,  alpha);
    case 3:  return RGBA32(0,   cx,  255, alpha);
    case 4:  return RGBA32(cx,  0,   255, alpha);
    default: return RGBA32(255, 0,   cx,  alpha);
  }
}

static void updateZoomiesTrail(P64::Object& obj, float dt, bool active)
{
  if (!gZoomiesTrail && !active) return;
  auto* t = ensureTrailInit(obj);
  if (!t) return;

  t->huePhase += dt * 1.8f;
  if (t->huePhase >= 1.0f) t->huePhase -= 1.0f;

  for (int i = 0; i < P64::User::TRAIL_SLOTS; ++i) {
    if (t->life[i] > 0.0f) {
      t->life[i] -= dt * P64::User::TRAIL_FADE_SPEED;
      if (t->life[i] < 0.0f) t->life[i] = 0.0f;
    }
  }

  if (!active) {
    t->sampleTimer = P64::User::TRAIL_SAMPLE_TIME;
    return;
  }

  t->sampleTimer += dt;
  if (t->sampleTimer < P64::User::TRAIL_SAMPLE_TIME) return;
  t->sampleTimer = 0.0f;

  auto* anim = obj.getComponent<P64::Comp::AnimModel>();
  if (!anim || !anim->skelMain.boneMatricesFP) return;

  const auto& skel = anim->skelMain;
  const T3DMat4FP* curBones = skel.boneMatricesFP + skel.currentBufferIdx * t->boneCount;

  t->head = (t->head + 1) % P64::User::TRAIL_SLOTS;
  t->life[t->head] = 1.0f;

  P64::Renderer::fillModelMatrixFP(
    t->worldMat(t->head),
    obj.scale * P64::User::TRAIL_SCALE_BOOST,
    obj.rot,
    obj.pos,
    anim->vertexScale
  );
  std::memcpy(t->boneMats(t->head), curBones, static_cast<size_t>(t->boneCount) * sizeof(T3DMat4FP));
}

static void drawZoomiesTrail(P64::Object& obj)
{
  auto* t = gZoomiesTrail;
  if (!t) return;

  auto* anim = obj.getComponent<P64::Comp::AnimModel>();
  if (!anim || !anim->model) return;

  bool anyAlive = false;
  for (int step = 0; step < P64::User::VISIBLE_TRAILS; ++step) {
    const int idx = (t->head - step + P64::User::TRAIL_SLOTS) % P64::User::TRAIL_SLOTS;
    if (t->life[idx] > 0.02f) {
      anyAlive = true;
      break;
    }
  }
  if (!anyAlive) return;

  P64::DrawLayer::use3D(1);

  rdpq_sync_pipe();
  rdpq_mode_push();
  rdpq_set_mode_standard();
  rdpq_mode_begin();
    rdpq_mode_zbuf(true, false);
    rdpq_mode_fog(0);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_combiner(
      P64::User::TRAIL_SHADED_VOLUME
        ? RDPQ_COMBINER1((SHADE, 0, PRIM, 0), (0, 0, 0, PRIM))
        : RDPQ_COMBINER_FLAT
    );
  rdpq_mode_end();

  t3d_state_set_drawflags(
    P64::User::TRAIL_SHADED_VOLUME
      ? static_cast<T3DDrawFlags>(T3D_FLAG_DEPTH | T3D_FLAG_SHADED | T3D_FLAG_CULL_BACK)
      : static_cast<T3DDrawFlags>(T3D_FLAG_DEPTH | T3D_FLAG_CULL_BACK)
  );

  for (int step = P64::User::VISIBLE_TRAILS - 1; step >= 0; --step) {
    const int idx = (t->head - step + P64::User::TRAIL_SLOTS) % P64::User::TRAIL_SLOTS;
    const float life = t->life[idx];
    if (life <= 0.02f) continue;

    t3d_matrix_set(t->worldMat(idx), true);
    const float hue = t->huePhase + step * 0.17f;
    const uint8_t alpha = static_cast<uint8_t>(life * 175.0f);
    rdpq_set_prim_color(trailNeonHue(hue, alpha));

    T3DModelIter it = t3d_model_iter_create(anim->model, T3D_CHUNK_TYPE_OBJECT);
    while (t3d_model_iter_next(&it)) {
      t3d_model_draw_object(it.object, t->boneMats(idx));
    }
  }

  rdpq_set_prim_color({255, 255, 255, 255});
  rdpq_mode_pop();
  P64::DrawLayer::useDefault();
}

// Collision layer 1 is the enemy layer. Masks are bits, so layer 1 = 1 << 1
static constexpr uint8_t ENEMY_LAYER_MASK = 1 << 1;
static constexpr float KNOCKBACK_TIME = 0.18f; // no steering during this time

// Checks if the player touches a collider on the enemy layer.
// If so, returns true and sets dirX/dirZ to the direction pointing away from it.
static bool touchesEnemy(P64::Object &obj, const P64::Coll::CharacterBody &body, float yaw, float &dirX, float &dirZ)
{
  const auto &s = body.getSettings();
  float innerHalfHeight = s.height * 0.5f - s.radius;
  if (innerHalfHeight < 0.0f) innerHalfHeight = 0.0f;

  // Slightly wider than the body: solid enemies stop the body before it overlaps them
  P64::Coll::CapsuleSweepHit hit;
  bool touching = obj.getScene().getCollision().capsuleSweep(
    obj.pos + s.centerOffset, {0.0f, 1.0f, 0.0f}, s.radius + 0.1f, innerHalfHeight,
    {0.0f, 0.0f, 0.0f},
    P64::Coll::RaycastColliderTypeFlags::COLLIDER_BODIES, ENEMY_LAYER_MASK,
    hit, &obj
  );
  if (!touching) return false;

  dirX = hit.normal.x;
  dirZ = hit.normal.z;
  float len = std::sqrt(dirX * dirX + dirZ * dirZ);
  if (len > 0.1f) {
    dirX /= len;
    dirZ /= len;
  } else {
    // Contact is straight above/below: push the player backwards
    dirX = -std::sin(yaw);
    dirZ = -std::cos(yaw);
  }
  return true;
}

// Checks if moving by 'displacement' this frame runs into a pushable prop (layer 2).
// Props are solid for the body, so without this zoomies would bounce off them like walls.
static bool runsIntoProp(P64::Object &obj, const P64::Coll::CharacterBody &body, const fm_vec3_t &displacement)
{
  const auto &s = body.getSettings();
  float innerHalfHeight = s.height * 0.5f - s.radius;
  if (innerHalfHeight < 0.0f) innerHalfHeight = 0.0f;

  P64::Coll::CapsuleSweepHit hit;
  return obj.getScene().getCollision().capsuleSweep(
    obj.pos + s.centerOffset, {0.0f, 1.0f, 0.0f}, s.radius + 0.05f, innerHalfHeight,
    displacement,
    P64::Coll::RaycastColliderTypeFlags::COLLIDER_BODIES, PROP_LAYER_MASK,
    hit, &obj
  );
}

namespace P64::Script::C4E8B9D13A5C0760
{
  P64_DATA_TYPE(User::CharacterData);
  static float footstepTimer = 0.0f;
  static float catMeowCooldown = 0.0f;

  // Spawns the fire effect
  static void syncFireFx(Object &obj, Data *data)
  {
    auto &scene = obj.getScene();
    Object *fx = data->fireFxId ? scene.getObjectById(data->fireFxId) : nullptr;

    if (fx) data->fireFxPending = false;
    else if (!data->fireFxPending) data->fireFxId = 0;

    if (gPlayerOnFire)
    {
      if (!data->fireFxId)
      {
        data->fireFxId = scene.addObject("Fire"_prefab, obj.pos);
        data->fireFxPending = true;
      }
      if (fx) fx->pos = obj.pos;
    }
    else if (fx)
    {
      scene.removeObject(*fx);
      data->fireFxId = 0;
    }
  }

  // The following functions are called by the engine at different points in the object's lifecycle.
  // If you don't need a specific function you can remove it.

  void init(Object& obj, Data *data)
  {
    // initialization, this is called once when the object spawns
    destroyZoomiesTrail();
    footstepTimer = 0.0f;
    catMeowCooldown = 0.0f;
    gPlayerObj = &obj;
    if (data->speed <= 0.0f) data->speed = 2.5f;
    if (data->stickMax <= 0.0f) data->stickMax = 80.0f;
    if (data->squashImpulse <= 0.0f) data->squashImpulse = 2.0f;
    if (data->stretchStiffness <= 0.0f) data->stretchStiffness = 220.0f;
    if (data->stretchDamping <= 0.0f) data->stretchDamping = 12.0f;
    if (data->motionStretch < 0.0f) data->motionStretch = 0.03f;
    if (data->accel <= 0.0f) data->accel = 4.5f;
    if (data->friction <= 0.0f) data->friction = 2.0f;
    if (data->turnSpeed <= 0.0f) data->turnSpeed = 8.0f;

    data->baseScale = obj.scale;
    data->x_stretch = 1.0f;
    data->y_stretch = 1.0f;
    data->z_stretch = 1.0f;
    data->x_stretch_vel = 0.0f;
    data->y_stretch_vel = 0.0f;
    data->z_stretch_vel = 0.0f;
    data->prevHorizSpeed = 0.0f;
    data->prevVertSpeed = 0.0f;
    data->velX = 0.0f;
    data->velZ = 0.0f;
    data->curYaw = 0.0f;

    if (data->zoomiesBoost <= 0.0f) data->zoomiesBoost = 1.25f;
      if(data->maxZoomiesSpeed <= 0.0f) data->maxZoomiesSpeed = 7.5f;
      if(data->bounceSteerLock < 0.0f) data->bounceSteerLock = 0.18f;
      data->bounceLockTimer = 0.0f;
      data->bounceCooldown = 0.0f;

    if (data->enemyKnockback <= 0.0f) data->enemyKnockback = 8.0f;
    data->knockbackTimer = 0.0f;
    if (data->zoomiesInvincibilityThreshold <= 0.0f) data->zoomiesInvincibilityThreshold = 0.8f;

    if (data->startLife <= 0) data->startLife = 10;
    data->life = data->startLife;
    gPlayerDamage = 0;
    gPlayerKnockbackX = 0.0f;
    gPlayerKnockbackZ = 0.0f;
    gPlayerMovable = true;

    if (data->currentAttack == 0)
      data->currentAttack = 1;

    data->zoomiesGauge = 0.0f;
    gZoomiesGaugeGain = 0.0f;
    gEnemyKills = 0;
    if (data->zoomiesGaugePerKill < 0.0f) data->zoomiesGaugePerKill = 0.0f;

    data->attackCooldown = 0.0f;
    data->spillPosX = 0.0f;
    data->spillPosZ = 0.0f;
    data->bounceCombo = 0;
    data->bounceComboTimer = 0.0f;

    data->roomInitialized = false;
    data->roomRate = 0.0f;
    gPlayerDifficultyFactor = 0.0f;

    if (data->burnDamagePerSec < 0.0f) data->burnDamagePerSec = 3.0f;
    if (data->burnMinTime <= 0.0f) data->burnMinTime = 2.0f;
    if (data->burnMaxTime < data->burnMinTime) data->burnMaxTime = data->burnMinTime;
    data->burnTimer = 0.0f;
    data->burnDamageAcc = 0.0f;
    data->fireFxId = 0;
    data->fireFxPending = false;
    gPlayerIgnite = false;
    gPlayerOnFire = false;
  }

  void destroy(Object& obj, Data *data)
  {
    // clean-up, this is called when the object gets deleted
    footstepTimer = 0.0f;
    catMeowCooldown = 0.0f;
    destroyZoomiesTrail();
    if (gPlayerObj == &obj) gPlayerObj = nullptr; // This is used to clean up some unused pointed ref
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    data->attack = 0;

    // Perks: recomputed every frame so a level change applies right away
    data->gaugeFillRate = perkValue(data->perkGaugeFillLevel, data->gaugeFillBase, data->gaugeFillMult, data->gaugeFillMin, data->gaugeFillMax);
    data->moveSpeedFactor = perkValue(data->perkSpeedLevel, data->speedPerkBase, data->speedPerkMult, data->speedPerkMin, data->speedPerkMax);
    data->attackDelayFactor = perkValue(data->perkAttackDelayLevel, data->attackDelayBase, data->attackDelayMult, data->attackDelayMin, data->attackDelayMax);
    data->damageFactor = perkValue(data->perkDamageLevel, data->damagePerkBase, data->damagePerkMult, data->damagePerkMin, data->damagePerkMax);
    gPlayerDamageFactor = data->damageFactor;

    // Zoomies gauge: collect what the fires and killed enemies gave us since the last frame
    float gaugeGain = gZoomiesGaugeGain + gEnemyKills * data->zoomiesGaugePerKill;
    data->zoomiesGauge += gaugeGain * data->gaugeFillRate;
    gZoomiesGaugeGain = 0.0f;
    gEnemyKills = 0;
    if (data->zoomiesGauge > 1.0f) data->zoomiesGauge = 1.0f;

    // Star power: zoomies near top speed ignores all damage
    float moveSpeed = std::sqrt(data->velX * data->velX + data->velZ * data->velZ);
    bool starPower = data->zoomies && moveSpeed >= data->maxZoomiesSpeed * data->zoomiesInvincibilityThreshold;

    // Apply the damage enemies dealt since the last frame
    if (gPlayerDamage > 0 && !starPower)
    {
      data->life -= gPlayerDamage;
      if (data->life <= 0)
      {
        data->life = 0;
      }
      // Apply knockback velocity
      if (data->knockbackTimer <= 0.0f) {
        data->velX += gPlayerKnockbackX;
        data->velZ += gPlayerKnockbackZ;
        data->knockbackTimer = KNOCKBACK_TIME;
      }

    }
    if (data->life > data->startLife) data->life = data->startLife; // Life cap
    
    // We don't have any more damage to apply, so we reset the damage counter
    gPlayerDamage = 0;
    gPlayerKnockbackX = 0.0f;
    gPlayerKnockbackZ = 0.0f;

    // Burning: touching a small fire restarts the timer (it doesn't stack)
    if (gPlayerIgnite)
    {
      float r = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
      data->burnTimer = data->burnMinTime + r * (data->burnMaxTime - data->burnMinTime);
      gPlayerIgnite = false;
    }
    if (data->burnTimer > 0.0f)
    {
      data->burnTimer -= deltaTime;
      // No burn damage in zoomies (even when standing still)
      if (!data->zoomies)
      {
        data->burnDamageAcc += data->burnDamagePerSec * deltaTime;
        int burnDamage = static_cast<int>(data->burnDamageAcc);
        if (burnDamage > 0)
        {
          data->burnDamageAcc -= burnDamage;
          data->life -= burnDamage;
          if (data->life < 0) data->life = 0;
        }
      }
      if (data->burnTimer <= 0.0f)
      {
        data->burnTimer = 0.0f;
        data->burnDamageAcc = 0.0f;
      }
    }
    gPlayerOnFire = data->burnTimer > 0.0f;
    syncFireFx(obj, data);

    if (deltaTime <= 0.0001f) {
      updateZoomiesTrail(obj, deltaTime, false);
      return;
    }

    auto *cb = obj.getComponent<P64::Comp::CharBody>();
    if(!cb) {
      updateZoomiesTrail(obj, deltaTime, false);
      return;
    }
    auto &body = cb->getBody();

    // Frozen: stop in place, ignore input until gPlayerMovable is back to true
    if (!gPlayerMovable)
    {
      data->velX = 0.0f;
      data->velZ = 0.0f;
      setAnim(obj, ANIM_IDLE);
      updateZoomiesTrail(obj, deltaTime, false);
      return;
    }

    if(data->bounceLockTimer > 0.0f) data->bounceLockTimer -= deltaTime;
    if(data->bounceCooldown > 0.0f) data->bounceCooldown -= deltaTime;
    if(data->knockbackTimer > 0.0f) data->knockbackTimer -= deltaTime;
    if(data->attackCooldown > 0.0f) data->attackCooldown -= deltaTime;
    if(catMeowCooldown > 0.0f) catMeowCooldown -= deltaTime;

    // bounce combo expires if no new bounce happens in time
    if (data->bounceCombo > 0)
    {
      data->bounceComboTimer -= deltaTime;
      if (data->bounceComboTimer <= 0.0f)
      {
        data->bounceCombo = 0;
      }
    }

    auto inp = joypad_get_inputs(JOYPAD_PORT_1);
    float sx = inp.stick_x / data->stickMax;
    float sy = inp.stick_y / data->stickMax;
    float len = std::sqrt(sx * sx + sy * sy);

    // A starts zoomies when the gauge is full. In zoomies the gauge drains and A does nothing;
    // zoomies only stops once the gauge is empty (putting out fires refills it and makes it last longer).
    auto btns = joypad_get_buttons_pressed(JOYPAD_PORT_1);
    bool stopZoomies = false;
    if (!data->zoomies) {
      if (btns.a && data->zoomiesGauge >= 1.0f){
        data->zoomies = true;
      } else if (btns.a && data->zoomiesGauge < 1.0f && catMeowCooldown <= 0.0f) {
        P64::User::playSfx(
          "Audio/SFX/CatPlayer/normal_meow.wav64"_asset,
          0.9f, // Volume
          P64::User::randomFloat(1.2f, 2.6f) // Pitch
        );
        catMeowCooldown = 0.2f;
      }
    } else {
      data->zoomiesGauge -= data->zoomiesGaugeDecaySpeed * deltaTime;
      if (data->zoomiesGauge <= 0.0f) stopZoomies = true;
    }
    if (stopZoomies) {
      data->zoomies = false;
      data->zoomiesGauge = 0.0f;
      // leaving zoomies clears any leftover bounce state
      data->bounceLockTimer = 0.0f;
      data->bounceCooldown = 0.0f;
      data->bounceComboTimer = 0.0f;
      data->bounceCombo = 0;
    }

    if (attackAnimTimer > 0.0f) {
      attackAnimTimer -= deltaTime;
    }

    // attack selection based on the current attack
    // 1 = basic punch, 2 = spill water
    if (btns.b && data->attackCooldown <= 0.0f) {
      attackAnimTimer = 0.35f;

      switch (data->currentAttack) {
        case 1:
        default:
          data->attack = 1;
          data->attackCooldown = 0.45f * data->attackDelayFactor;
          playAnimFromStart(obj, ANIM_PUNCH);
          break;

        case 2:
        {
          data->attack = 2;
          data->attackCooldown = 1.40f * data->attackDelayFactor;
          // Spill water puts the cat's fire out at once
          data->burnTimer = 0.0f;
          data->burnDamageAcc = 0.0f;
          gPlayerOnFire = false;
          playAnimFromStart(obj, ANIM_PUNCH);

          float aimYaw = data->curYaw;
          float targetYaw, targetDist;
          if (findAimAssistTarget(obj, data->curYaw, 3.5f, 0.60f, 0.85f, 0.15f, true, targetYaw, targetDist))
          {
            float diff = wrapAngle(targetYaw - data->curYaw);
            if (diff >  0.35f) diff =  0.35f;
            if (diff < -0.35f) diff = -0.35f;
            aimYaw = wrapAngle(data->curYaw + diff);
          }

          data->spillPosX = obj.pos.x;
          data->spillPosZ = obj.pos.z;
          User::gWaterPendingYaw = aimYaw;
          obj.getScene().addObject("prefabs/watertrust"_prefab, obj.pos);
          break;
        }
      }
    }

    float targetVx = 0.0f;
    float targetVz = 0.0f;
    //if the stick value is greater than the deadzone, the animation is set to running and the player moves.
    //else, the animation is set to idle.
    if (len > 0.08f) // 0.08f is the deadzone for the stick value.
    {
      if(len > 1.0f) {
        sx /= len;
        sy /= len;
      }
      targetVx = sx * data->speed * data->moveSpeedFactor;
      targetVz = -sy * data->speed * data->moveSpeedFactor;

      if (attackAnimTimer <= 0.0f)
      {
        if (auto *anim = obj.getComponent<P64::Comp::AnimModel>()) {
          if (anim->getMainAnim() == anim->getAnim(ANIM_PUNCH) || anim->getMainAnim() == anim->getAnim(ANIM_JUMP)) {
            t3d_anim_set_time(anim->getMainAnim(), 0.0f);
          }
        }
        setAnim(obj, (len > 0.08f) ? ANIM_RUNNING : ANIM_IDLE);
      }
    } 
    else 
    {
      if (attackAnimTimer <= 0.0f)
      {
        setAnim(obj, ANIM_IDLE);
      }
    }

    // Touching anything on the enemy layer knocks the player away from it,
    // or bounces and boosts the player like walls do when in zoomies
    float knockX, knockZ;
    if (data->knockbackTimer <= 0.0f && touchesEnemy(obj, body, data->curYaw, knockX, knockZ))
    {
      if (data->zoomies)
      {
        float speed = std::sqrt(data->velX * data->velX + data->velZ * data->velZ);
        float dot = data->velX * knockX + data->velZ * knockZ; // below 0 = moving into the enemy

        // Already leaving fast enough (e.g. just bounced): keep going
        if (dot < 0.0f || speed < data->enemyKnockback)
        {
          float dirX = knockX;
          float dirZ = knockZ;
          if (dot < 0.0f && speed > 0.5f)
          {
            // Reflection keeps the same speed, so dividing by it gives a direction
            dirX = (data->velX - 2.0f * dot * knockX) / speed;
            dirZ = (data->velZ - 2.0f * dot * knockZ) / speed;
          }

          float newSpeed = speed * data->zoomiesBoost;
          if (newSpeed < data->enemyKnockback) newSpeed = data->enemyKnockback;
          if (newSpeed > data->maxZoomiesSpeed) newSpeed = data->maxZoomiesSpeed;

          data->velX = dirX * newSpeed;
          data->velZ = dirZ * newSpeed;
          data->bounceLockTimer = data->bounceSteerLock;
          data->knockbackTimer = data->bounceSteerLock;
          data->attack = 3;
          data->bounceCombo++;
          User::addScore(25 * (uint32_t)data->bounceCombo);
          data->bounceComboTimer = 2.5f;
          debugf("Bounce combo: %d\n", data->bounceCombo);
        }
      }
      else
      {
        data->velX = knockX * data->enemyKnockback;
        data->velZ = knockZ * data->enemyKnockback;
        data->knockbackTimer = KNOCKBACK_TIME;
        data->bounceLockTimer = 0.0f;
      }
    }

    if(data->bounceLockTimer <= 0.0f && data->knockbackTimer <= 0.0f)
    {
      float curSpeed = std::sqrt(data->velX * data->velX + data->velZ * data->velZ);

      if(data->zoomies && curSpeed > data->speed && len > 0.08f)
      {
        float desiredDirX = sx;
        float desiredDirZ = -sy;
        float curDirX = data->velX / curSpeed;
        float curDirZ = data->velZ / curSpeed;

        float steerBlend = data->accel * deltaTime;
        if(steerBlend > 1.0f) steerBlend = 1.0f;

        float newDirX = curDirX + (desiredDirX - curDirX) * steerBlend;
        float newDirZ = curDirZ + (desiredDirZ - curDirZ) * steerBlend;
        float dirLen = std::sqrt(newDirX * newDirX + newDirZ * newDirZ);
        if(dirLen > 0.0001f)
        {
          data->velX = (newDirX / dirLen) * curSpeed;
          data->velZ = (newDirZ / dirLen) * curSpeed;
        }
      }else{
        float postFriction = data->friction;
        if (data->zoomies){
          postFriction = data->friction * 0.4f;
        }
        float rate = (len > 0.08f) ? data->accel : postFriction;
        float blend = rate * deltaTime;
        if(blend > 1.0f) blend = 1.0f;
        data->velX += (targetVx - data->velX) * blend;
        data->velZ += (targetVz - data->velZ) * blend;
      }
    }

    float preVelX = data->velX;
    float preVelZ = data->velZ;
    float preSpeed = std::sqrt(preVelX * preVelX + preVelZ * preVelZ);

    data->moveVelX = preVelX;
    data->moveVelZ = preVelZ;
    data->wishVelX = targetVx;
    data->wishVelZ = targetVz;

    // In zoomies, ramming a prop launches it (see Prop.cpp) instead of bouncing the cat back
    bool ramsProp = data->zoomies && preSpeed > 0.5f &&
      runsIntoProp(obj, body, {preVelX * deltaTime, 0.0f, preVelZ * deltaTime});

    // Routine to disallow the cat from switching screen if stick isn't directed toward the door.
    int32_t roomX = (int32_t)floorf(obj.pos.x * 0.1f + 0.5f);
    int32_t roomZ = (int32_t)floorf(obj.pos.z * 0.1f + 0.5f);

    if (!data->roomInitialized)
    {
      data->prevRoomX = roomX;
      data->prevRoomZ = roomZ;
      data->roomInitialized = true;
    }

    constexpr float TAU = 10.0f; // averaging window in seconds
    float decay = deltaTime / TAU;
    if (decay > 1.0f) decay = 1.0f;
    data->roomRate -= data->roomRate * decay;

    if (roomX != data->prevRoomX || roomZ != data->prevRoomZ)
    {
      data->roomRate += 1.0f / TAU;
      // debugf("Difficulty-pre: %.3f\n", gPlayerDifficultyFactor);
      // debugf("Difficulty-post: %.3f\n", data->roomRate);
    }

    gPlayerDifficultyFactor = data->roomRate;

    data->prevRoomX = roomX;
    data->prevRoomZ = roomZ;

    float localX = obj.pos.x - roomX * 10.0f; // [-5, +5)
    float localZ = obj.pos.z - roomZ * 10.0f; // [-5, +5)

    constexpr float EDGE_THRESHOLD = 4.5f; // 4.5 = within 0.5m of the room boundary (2.5 bounces halfway into the room)
    int zoneX = (localX < -EDGE_THRESHOLD) ? -1 : (localX > EDGE_THRESHOLD) ? 1 : 0;
    int zoneZ = (localZ < -EDGE_THRESHOLD) ? -1 : (localZ > EDGE_THRESHOLD) ? 1 : 0;

    int stickDirX = sign(sx, 0.08f);
    int stickDirZ = sign(-sy, 0.08f);

    if (zoneX != 0 && stickDirX != zoneX && data->velX * zoneX > 0.0f)
    {
      data->velX = -data->velX * 0.5f;
    }
    if (zoneZ != 0 && stickDirZ != zoneZ && data->velZ * zoneZ > 0.0f)
    {
      data->velZ = -data->velZ * 0.5f;
    }

    body.inputVelocity = {data->velX, 0.0f, data->velZ};

    // Check if the player is getting pushing into the ground (y < 0) and if so, push them up to avoid falling through the floor.
    if (obj.pos.y < 0.0f)
    {
      obj.pos.y = 0.0f;
      fm_vec3_t bodyVel = body.getVelocity();
      bodyVel.y = 0.0f;
      body.setVelocity(bodyVel);
    }

    fm_vec3_t prevPos = obj.pos;
    body.moveAndSlide(deltaTime);

    float dx = (obj.pos.x - prevPos.x) / deltaTime;
    float dy = (obj.pos.y - prevPos.y) / deltaTime;
    float dz = (obj.pos.z - prevPos.z) / deltaTime;

    bool bounced = false;
    if(data->zoomies && !ramsProp && data->bounceCooldown <= 0.0f && preSpeed > 0.5f)
    {
      float blockedX = dx - preVelX;
      float blockedZ = dz - preVelZ;
      float blockedLen = std::sqrt(blockedX * blockedX + blockedZ * blockedZ);

      bool hitWallLike = !body.isOnFloor() || body.isOnSteepSurface() || (blockedLen > preSpeed * 0.35f);
      if(hitWallLike && blockedLen > preSpeed * 0.25f)
      {
        float nx = blockedX / blockedLen;
        float nz = blockedZ / blockedLen;
        float dot = preVelX * nx + preVelZ * nz;

        if(dot < 0.0f)
        {
          float refX = preVelX - 2.0f * dot * nx;
          float refZ = preVelZ - 2.0f * dot * nz;
          float refLen = std::sqrt(refX * refX + refZ * refZ);

          if(refLen > 0.0001f)
          {
            float newSpeed = preSpeed * data->zoomiesBoost;
            if(newSpeed > data->maxZoomiesSpeed) newSpeed = static_cast<float>(data->maxZoomiesSpeed);

            data->velX = (refX / refLen) * newSpeed;
            data->velZ = (refZ / refLen) * newSpeed;
            data->bounceLockTimer = data->bounceSteerLock;
            data->bounceCooldown = 0.08f;
            bounced = true;
          }
        }
      }
    }

    if(ramsProp)
    {
      // Keep the zoomies speed: the prop gets launched out of the way next physics step
      data->velX = preVelX;
      data->velZ = preVelZ;
    }
    else if(!bounced)
    {
      data->velX = dx;
      data->velZ = dz;
    }

    float horizSpeed = std::sqrt(dx * dx + dz * dz);
    float vertSpeed  = std::fabs(dy);

    constexpr float FOOTSTEP_INTERVAL = 0.38f;
    if (body.isOnFloor() && horizSpeed > 0.1f)
    {
      footstepTimer -= deltaTime;
      if (footstepTimer <= 0.0f)
      {
        P64::User::playSfx(
          "Audio/SFX/CatPlayer/FootStep.wav64"_asset,
          0.5f, // Volume
          P64::User::randomFloat(1.7f, 2.1f) // Pitch
        );
        footstepTimer = std::clamp(FOOTSTEP_INTERVAL * 4.0f / horizSpeed, 0.05f, 0.6f);
      }
    }
    else
    {
      footstepTimer = 0.0f;
    }

    float dHoriz = horizSpeed - data->prevHorizSpeed;
    float dVert  = vertSpeed  - data->prevVertSpeed;
    data->prevHorizSpeed = horizSpeed;
    data->prevVertSpeed  = vertSpeed;

    float horizKick = dHoriz * data->squashImpulse;
    data->z_stretch_vel += horizKick;
    data->x_stretch_vel -= horizKick * 0.5f;
    data->y_stretch_vel -= horizKick * 0.5f;

    float vertKick = dVert * data->squashImpulse;
    data->y_stretch_vel += vertKick;
    data->x_stretch_vel -= vertKick * 0.5f;
    data->z_stretch_vel -= vertKick * 0.5f;

    float stretchZ = horizSpeed * data->motionStretch;
    float stretchY = vertSpeed  * data->motionStretch;
    if (stretchZ > 0.35f) stretchZ = 0.35f;
    if (stretchY > 0.35f) stretchY = 0.35f;

    float targetZ = 1.0f + stretchZ - stretchY * 0.5f;
    float targetY = 1.0f + stretchY - stretchZ * 0.5f;
    float targetX = 1.0f - (stretchZ + stretchY) * 0.5f;

    // Step the springs (Like lerp, but with bouncy/overshoot effect, not possible with simple lerp function)
    float dt = (deltaTime > 0.05f) ? 0.05f : deltaTime;

    data->x_stretch = springStep(data->x_stretch, targetX, data->x_stretch_vel, data->stretchStiffness, data->stretchDamping, dt);
    data->y_stretch = springStep(data->y_stretch, targetY, data->y_stretch_vel, data->stretchStiffness, data->stretchDamping, dt);
    data->z_stretch = springStep(data->z_stretch, targetZ, data->z_stretch_vel, data->stretchStiffness, data->stretchDamping, dt);

    obj.scale.x = data->baseScale.x * data->x_stretch;
    obj.scale.y = data->baseScale.y * data->y_stretch;
    obj.scale.z = data->baseScale.z * data->z_stretch;

    float attackYaw = data->curYaw;
    float targetYaw, targetDist;
    bool isWater = (data->currentAttack == 2);

    float velSpeed = std::sqrt(data->velX * data->velX + data->velZ * data->velZ);
    if((bounced || data->bounceLockTimer > 0.0f) && velSpeed > 0.1f)
    {
      float velYaw = atan2f(data->velX, data->velZ);
      float diff = wrapAngle(velYaw - data->curYaw);

      float turnBlend = (bounced ? 1.0f : data->turnSpeed * 2.0f * deltaTime);
      if(turnBlend > 1.0f) turnBlend = 1.0f;
      data->curYaw = wrapAngle(data->curYaw + diff * turnBlend);
      fm_quat_from_euler_zyx(&obj.rot, 0.0f, data->curYaw, 0.0f);
    }
    else if (attackAnimTimer > 0.15f && findAimAssistTarget(
      obj, data->curYaw,
      isWater ? 3.5f : 2.5f,
      isWater ? 0.60f : 3.14159265f,
      0.85f, 0.15f, isWater, targetYaw, targetDist))
    {
      float diff = wrapAngle(targetYaw - data->curYaw);
      if (isWater) {
        if (diff >  0.35f) diff =  0.35f;
        if (diff < -0.35f) diff = -0.35f;
      }

      float turnBlend = 20.0f * deltaTime;
      if (turnBlend > 1.0f) turnBlend = 1.0f;
      data->curYaw = wrapAngle(data->curYaw + diff * turnBlend);
      fm_quat_from_euler_zyx(&obj.rot, 0.0f, data->curYaw, 0.0f);

      attackYaw = targetYaw;
    }
    else if(len > 0.08f)
    {
      float stickYaw = atan2f(sx, -sy);
      float diff = wrapAngle(stickYaw - data->curYaw);

      float turnBlend = data->turnSpeed * deltaTime;
      if(turnBlend > 1.0f) turnBlend = 1.0f;
      data->curYaw = wrapAngle(data->curYaw + diff * turnBlend);
      fm_quat_from_euler_zyx(&obj.rot, 0.0f, data->curYaw, 0.0f);
    }

    gPlayerX = obj.pos.x;
    gPlayerZ = obj.pos.z;
    gPlayerYaw = (data->attack == 1) ? attackYaw : data->curYaw;
    gPlayerAttack = data->attack;

    syncFireFx(obj, data);

    const float trailSpeed = std::sqrt(data->velX * data->velX + data->velZ * data->velZ);
    const bool trailActive = data->zoomies
      && trailSpeed >= data->maxZoomiesSpeed * data->zoomiesInvincibilityThreshold;
    updateZoomiesTrail(obj, deltaTime, trailActive);
  }

  void fixedUpdate(Object& obj, Data *data, float fixedDeltaTime)
  {
    // this is called on the fixed physics timestep before collision/physics are stepped
  }

  void draw(Object& obj, Data *data, float deltaTime)
  {
    // this is called once every frame, and for every active camera.
    drawZoomiesTrail(obj);

    // Zoomies gauge bar, drawn on the "2D" layer (on top of the 3D scene)
    constexpr float BAR_X = 20.0f, BAR_Y = 210.0f;   // screen pixels (320x240)
    constexpr float BAR_LIFE_X = 20.0f, BAR_LIFE_Y = 30.0f; // Unused yet, will be used to render a basic life bar
    constexpr float BAR_W = 100.0f, BAR_H = 8.0f;

    DrawLayer::use2D();
    rdpq_sync_pipe();

    // Border/background
    rdpq_set_mode_fill({12, 15, 20, 200}); // Dark blue
    rdpq_fill_rectangle(BAR_X - 1, BAR_Y - 1, BAR_X + BAR_W + 1, BAR_Y + BAR_H + 1);
    rdpq_fill_rectangle(BAR_LIFE_X - 1, BAR_Y - 1, BAR_LIFE_X + BAR_W + 1, BAR_LIFE_Y + BAR_H + 1);

    static float blink = 0.0f;
    blink += deltaTime;
    color_t fill = {255, 160, 50, 255}; // orange
    if (data->zoomies) fill = {255, 120, 20, 255}; // bright orange
    else if (data->zoomiesGauge >= 1.0f)
      fill = (std::fmod(blink, 0.4f) < 0.2f) ? color_t{255, 255, 255, 255} : color_t{255, 230, 40, 255}; // white/yellow blink when full

    float fillW = BAR_W * data->zoomiesGauge;
    if (fillW >= 1.0f) {
      rdpq_set_fill_color(fill);
      rdpq_fill_rectangle(BAR_X, BAR_Y, BAR_X + fillW, BAR_Y + BAR_H);
    }

    rdpq_set_fill_color({50, 255, 90, 255});
    rdpq_fill_rectangle(BAR_LIFE_X, BAR_LIFE_Y, BAR_LIFE_X + (BAR_W * (float(data->life) / 100)), BAR_LIFE_Y + BAR_H);

    DrawLayer::useDefault();
  }

  void onEvent(Object& obj, Data *data, const ObjectEvent &event)
  {
    // generic events an object can receive
    switch(event.type)
    {
      case EVENT_TYPE_READY: // object is fully initialized, no update call has happened yet
      break;
      case EVENT_TYPE_ENABLE: // object got enabled
      break;
      case EVENT_TYPE_DISABLE: // object got disabled
      break;

      // you can check for your own custom types here too
    }
  }

  void onCollision(Object& obj, Data *data, const Coll::CollEvent& event)
  {
    // collision callbacks, only used if any collider is attached
  }
}
