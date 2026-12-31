#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "scene/components/rigidBody.h"
#include "scene/components/collBody.h"
#include "scene/components/charBody.h"
#include <bit>
#include <cmath>
#include <cstdlib>
#include "CharacterData.h"
#include "PropData.h"
#include "Fracture_VFX.h"

namespace
{
  constexpr float SPAWN_GRACE = 0.3f;// no reactions right after spawning (debris landing...)
  constexpr float OOB_Y = -3.0f; // same as destroyOob
  constexpr float PUSH_CORRECTION = 6.0f; // extra push speed per meter of overlap

  float randRange(float min, float max)
  {
    return min + (max - min) * (float)(rand() % 1000) / 999.0f;
  }

  // std::isfinite() is always true with -ffast-math, so check the bits
  bool isNotFinite(float v)
  {
    return (std::bit_cast<uint32_t>(v) & 0x7F800000) == 0x7F800000;
  }

  // Drawing an object that fell too far (or with an invalid transform) crashes the console
  bool isOutOfWorld(const P64::Object &obj)
  {
    return isNotFinite(obj.pos.x) || isNotFinite(obj.pos.y) || isNotFinite(obj.pos.z)
      || isNotFinite(obj.rot.x) || isNotFinite(obj.rot.y) || isNotFinite(obj.rot.z) || isNotFinite(obj.rot.w)
      || obj.pos.y <= OOB_Y;
  }

  float clamp(float v, float min, float max)
  {
    return v < min ? min : (v > max ? max : v);
  }

  fm_vec3_t closestOnBox(const P64::Object &obj, const P64::Coll::Collider &box, float x, float z, float minY, float maxY, float &outY)
  {
    const fm_vec3_t half = box.halfExtend() * obj.scale;
    fm_vec3_t closest = box.worldCenter();

    for (int i = 0; i < 4; ++i) {
      outY = clamp(closest.y, minY, maxY);
      fm_vec3_t local = box.toLocalSpace({x, outY, z});
      local.x = clamp(local.x, -half.x, half.x);
      local.y = clamp(local.y, -half.y, half.y);
      local.z = clamp(local.z, -half.z, half.z);
      closest = box.toWorldSpace(local);
    }
    return closest;
  }
}

namespace P64::Script::C7A3D5E91B2F4068
{
  P64_DATA_TYPE(User::PropData);

  static void spawnAt(Object &obj, PrefabRef &ref, float spread)
  {
    fm_vec3_t pos = obj.pos;
    if (spread > 0.0f) {
      pos.x += randRange(-spread, spread);
      pos.z += randRange(-spread, spread);
    }
    obj.getScene().addObject(ref.get(), pos, obj.scale, obj.rot);
  }

  static void breakProp(Object &obj, Data *data)
  {
    // fixedUpdate can run several times before the engine deletes us:
    // never spawn the pieces or call remove() twice
    if (data->broken) return;
    if (data->spawnReplacement) spawnAt(obj, data->replacementPrefab, 0.0f);

    PrefabRef *debris[4] = {&data->debris1, &data->debris2, &data->debris3, &data->debris4};
    uint8_t count = data->debrisCount > 4 ? 4 : data->debrisCount;
    for (uint8_t i = 0; i < count; ++i) {
      spawnAt(obj, *debris[i], data->debrisSpread);
    }

    if (data->spawnFracture) {
      User::FractureParams p;
      p.duration = data->fractureDuration;
      p.startScale = data->fractureStartScale;
      p.endScale = data->fractureEndScale;
      p.rise = data->fractureRise;
      if (data->fractureMatchTransform) {
        User::spawnFracture(obj.getScene(), data->fracturePrefab.get(), obj.pos, data->fractureColor, p, obj.scale, obj.rot);
      } else {
        User::spawnFracture(obj.getScene(), data->fracturePrefab.get(), obj.pos, data->fractureColor, p);
      }
    }

    if (data->removeOnBreak) {
      data->broken = true;
      obj.remove();
    } else {
      data->curLife = data->life;
    }
  }

  // Returns true if the prop broke (the object is then removed, stop using it)
  static bool damage(Object &obj, Data *data, int32_t amount)
  {
    if (amount <= 0) return false;
    data->curLife -= amount;
    if (data->curLife > 0) return false;
    breakProp(obj, data);
    return data->removeOnBreak;
  }

  void init(Object& obj, Data *data)
  {
    if (data->life <= 0) data->life = 1;
    data->curLife = data->life;
    data->age = 0.0f;
    data->bumpCooldown = 0.0f;
    data->hitCooldown = 0.0f;
    data->lastVel = {0.0f, 0.0f, 0.0f};
    data->wasTouching = false;
    data->kicked = false;
    data->broken = false;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    data->age += deltaTime;
    bool expired = data->despawnTime > 0.0f && data->age >= data->despawnTime;
    if (!data->broken && (expired || isOutOfWorld(obj))) {
      data->broken = true;
      obj.remove();
    }
  }

  void fixedUpdate(Object& obj, Data *data, float fixedDeltaTime)
  {
    if (data->broken) return;
    auto *rbComp = obj.getComponent<P64::Comp::RigidBody>();
    auto *collComp = obj.getComponent<P64::Comp::CollBody>();
    if (!rbComp || !collComp) return;
    auto &rb = rbComp->getBody();

    if (data->bumpCooldown > 0.0f) data->bumpCooldown -= fixedDeltaTime;
    if (data->hitCooldown > 0.0f) data->hitCooldown -= fixedDeltaTime;

    fm_vec3_t vel = rb.linearVelocity();

    // Debris: launched once, away from the player and up
    if (!data->kicked) {
      data->kicked = true;
      if (data->spawnKick > 0.0f) {
        float awayX = obj.pos.x - gPlayerX;
        float awayZ = obj.pos.z - gPlayerZ;
        float len = std::sqrt(awayX * awayX + awayZ * awayZ);
        if (len < 0.001f) { awayX = 0.0f; awayZ = 1.0f; len = 1.0f; }
        float k = data->spawnKick;
        vel.x = (awayX / len + randRange(-0.6f, 0.6f)) * k;
        vel.z = (awayZ / len + randRange(-0.6f, 0.6f)) * k;
        vel.y = k * randRange(0.6f, 1.0f);
        rb.setVelocity(vel);
        rb.setAngularVelocity({randRange(-6, 6), randRange(-6, 6), randRange(-6, 6)});
      }
      data->lastVel = vel;
      return;
    }

    bool canReact = data->age >= SPAWN_GRACE;
    bool velChanged = false;

    if (canReact && data->impactDamage > 0) {
      fm_vec3_t dv = vel - data->lastVel;
      if (fm_vec3_len(&dv) >= data->impactSpeed) {
        if (damage(obj, data, data->impactDamage)) return;
      }
    }

    Object *player = gPlayerObj;
    auto *pData = player ? player->getScriptData<User::CharacterData>() : nullptr;
    auto *pBody = player ? player->getComponent<P64::Comp::CharBody>() : nullptr;
    if (!pData || !pBody) {
      data->lastVel = vel;
      return;
    }

    const auto &ps = pBody->getBody().getSettings();
    const auto &box = collComp->collider.worldAabb();

    float feetY = player->pos.y + ps.centerOffset.y - ps.height * 0.5f;
    float headY = feetY + ps.height;

    // Player vs prop in XZ, using the closest point of the prop's box
    float lineY;
    const fm_vec3_t closest = closestOnBox(obj, collComp->collider, player->pos.x, player->pos.z, feetY, headY, lineY);
    float nx = closest.x - player->pos.x;
    float nz = closest.z - player->pos.z;
    float dist = std::sqrt(nx * nx + nz * nz);
    if (dist > 0.001f) {
      nx /= dist;
      nz /= dist;
    } else {
      // Player center is inside the box: push away from the box center
      nx = (box.min.x + box.max.x) * 0.5f - player->pos.x;
      nz = (box.min.z + box.max.z) * 0.5f - player->pos.z;
      float l = std::sqrt(nx * nx + nz * nz);
      if (l > 0.001f) { nx /= l; nz /= l; }
      else { nx = std::sin(pData->curYaw); nz = std::cos(pData->curYaw); }
    }

    bool verticalOverlap = feetY < box.max.y - 0.05f && headY > box.min.y
      && std::fabs(closest.y - lineY) < 0.1f;
    bool touching = verticalOverlap && dist <= ps.radius + data->touchMargin;

    // attacks
    if (canReact && data->hitDamage > 0 && data->hitCooldown <= 0.0f && pData->attack != 0) {
      float fwdX = std::sin(pData->curYaw);
      float fwdZ = std::cos(pData->curYaw);
      float facing = (dist < 0.001f) ? 1.0f : (fwdX * nx + fwdZ * nz);
      bool hit = false;
      switch (pData->attack) {
        case 1: hit = dist <= data->hitRange && facing >= 0.55f; break; // punch
        case 2: hit = dist <= data->hitRange * 2.0f && facing >= 0.70f; break; // water
        case 3: hit = touching; break; // dash
        default: break;
      }
      if (hit) {
        data->hitCooldown = 0.3f;
        if (damage(obj, data, data->hitDamage)) return;
        // Small knock in the attack direction
        if (data->pushable) {
          vel.x += nx * 2.0f;
          vel.z += nz * 2.0f;
          vel.y += 1.0f;
          velChanged = true;
        }
      }
    }

    if (!touching) {
      data->wasTouching = false;
      // Only write the velocity when we changed it: setVelocity() wakes the body up
      if (velChanged) rb.setVelocity(vel);
      data->lastVel = rb.linearVelocity();
      return;
    }

    // Player speed going into the prop: what it actually moves at, and what it wants to move at
    float moveIn = pData->moveVelX * nx + pData->moveVelZ * nz;
    float wishIn = pData->wishVelX * nx + pData->wishVelZ * nz;

    // bump
    if (canReact && data->bumpCooldown <= 0.0f && data->bumpSpeed > 0.0f && moveIn >= data->bumpSpeed) {
      data->bumpCooldown = 0.3f;
      if (damage(obj, data, data->bumpDamage)) return;
      if (data->pushable) {
        float launch = moveIn * data->bumpLaunch;
        vel.x = nx * launch;
        vel.z = nz * launch;
        vel.y = data->bumpLift;
        velChanged = true;
      }
    }
    // push
    else if (data->pushable) {
      float pushIn = (moveIn > wishIn ? moveIn : wishIn);
      if (pushIn > 0.05f) {
        if (!data->wasTouching && canReact) {
          if (damage(obj, data, data->pushDamage)) return;
        }

        // Slightly faster than the player so the cat doesn't stay glued/blocked
        float penetration = ps.radius - dist;
        float target = pushIn * data->pushFactor;
        if (penetration > 0.0f) target += penetration * PUSH_CORRECTION;
        if (target > data->maxPushSpeed) target = data->maxPushSpeed;

        // Only raise the horizontal speed along the push direction, never cancel it,
        // and leave the vertical speed to gravity. Walls are then handled by the solver.
        float cur = vel.x * nx + vel.z * nz;
        if (cur < target) {
          vel.x += nx * (target - cur);
          vel.z += nz * (target - cur);
          velChanged = true;
        }
      }
    }

    data->wasTouching = true;
    if (velChanged) rb.setVelocity(vel);
    data->lastVel = rb.linearVelocity();
  }

  void onCollision(Object& obj, Data *data, const Coll::CollEvent& event)
  {
  }
}
