#include "script/userScript.h"
#include "scene/sceneManager.h"
#include <t3d/t3dmodel.h>
#include <t3d/t3dskeleton.h>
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
#include <cmath>

namespace
{
  constexpr float DEG_TO_RAD = 3.14159265358979323846f / 180.0f;
  constexpr uint16_t MAX_CACHED_BONES = 64;

  inline float clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
  }

  inline T3DVec3 vec3Sub(const T3DVec3 &a, const T3DVec3 &b) {
    return T3DVec3{{ a.v[0] - b.v[0], a.v[1] - b.v[1], a.v[2] - b.v[2] }};
  }

  inline T3DVec3 vec3Add(const T3DVec3 &a, const T3DVec3 &b) {
    return T3DVec3{{ a.v[0] + b.v[0], a.v[1] + b.v[1], a.v[2] + b.v[2] }};
  }

  inline T3DVec3 vec3Scale(const T3DVec3 &a, float s) {
    return T3DVec3{{ a.v[0] * s, a.v[1] * s, a.v[2] * s }};
  }

  inline float vec3Dot(const T3DVec3 &a, const T3DVec3 &b) {
    return a.v[0] * b.v[0] + a.v[1] * b.v[1] + a.v[2] * b.v[2];
  }

  inline T3DVec3 vec3Cross(const T3DVec3 &a, const T3DVec3 &b) {
    return T3DVec3{{
      a.v[1] * b.v[2] - a.v[2] * b.v[1],
      a.v[2] * b.v[0] - a.v[0] * b.v[2],
      a.v[0] * b.v[1] - a.v[1] * b.v[0]
    }};
  }

  inline T3DVec3 vec3Norm(const T3DVec3 &v) {
    float lenSq = vec3Dot(v, v);
    if (lenSq <= 1e-10f) return T3DVec3{{ 0.0f, 0.0f, 1.0f }};
    return vec3Scale(v, 1.0f / sqrtf(lenSq));
  }

  inline T3DQuat quatNorm(const T3DQuat &q) {
    float lenSq = q.v[0]*q.v[0] + q.v[1]*q.v[1] + q.v[2]*q.v[2] + q.v[3]*q.v[3];
    if (lenSq <= 1e-10f) return T3DQuat{{ 0.0f, 0.0f, 0.0f, 1.0f }};
    float inv = 1.0f / sqrtf(lenSq);
    return T3DQuat{{ q.v[0]*inv, q.v[1]*inv, q.v[2]*inv, q.v[3]*inv }};
  }

  inline T3DQuat quatMul(const T3DQuat &a, const T3DQuat &b) {
    return T3DQuat{{
      a.v[3]*b.v[0] + a.v[0]*b.v[3] + a.v[1]*b.v[2] - a.v[2]*b.v[1],
      a.v[3]*b.v[1] - a.v[0]*b.v[2] + a.v[1]*b.v[3] + a.v[2]*b.v[0],
      a.v[3]*b.v[2] + a.v[0]*b.v[1] - a.v[1]*b.v[0] + a.v[2]*b.v[3],
      a.v[3]*b.v[3] - a.v[0]*b.v[0] - a.v[1]*b.v[1] - a.v[2]*b.v[2]
    }};
  }

  inline T3DVec3 quatRotateVec(const T3DQuat &q, const T3DVec3 &v) {
    T3DVec3 qv{{ q.v[0], q.v[1], q.v[2] }};
    T3DVec3 t = vec3Scale(vec3Cross(qv, v), 2.0f);
    return vec3Add(vec3Add(v, vec3Scale(t, q.v[3])), vec3Cross(qv, t));
  }

  inline T3DVec3 anyPerpUnit(const T3DVec3 &v) {
    T3DVec3 axis = (fabsf(v.v[0]) < 0.9f)
      ? T3DVec3{{ 1.0f, 0.0f, 0.0f }}
      : T3DVec3{{ 0.0f, 1.0f, 0.0f }};
    return vec3Norm(vec3Cross(axis, v));
  }

  inline T3DQuat quatFromTwoVectors(const T3DVec3 &from, const T3DVec3 &to) {
    float d = clampf(vec3Dot(from, to), -1.0f, 1.0f);
    if (d > 0.99999f) {
      return T3DQuat{{ 0.0f, 0.0f, 0.0f, 1.0f }};
    }
    if (d < -0.99999f) {
      T3DVec3 ortho = anyPerpUnit(from);
      return T3DQuat{{ ortho.v[0], ortho.v[1], ortho.v[2], 0.0f }};
    }
    T3DVec3 c = vec3Cross(from, to);
    return quatNorm(T3DQuat{{ c.v[0], c.v[1], c.v[2], 1.0f + d }});
  }

  inline T3DQuat quatSlerp(const T3DQuat &a, T3DQuat b, float t) {
    float d = a.v[0]*b.v[0] + a.v[1]*b.v[1] + a.v[2]*b.v[2] + a.v[3]*b.v[3];
    if (d < 0.0f) {
      b = T3DQuat{{ -b.v[0], -b.v[1], -b.v[2], -b.v[3] }};
      d = -d;
    }
    if (d > 0.9995f) {
      return quatNorm(T3DQuat{{
        a.v[0] + t * (b.v[0] - a.v[0]),
        a.v[1] + t * (b.v[1] - a.v[1]),
        a.v[2] + t * (b.v[2] - a.v[2]),
        a.v[3] + t * (b.v[3] - a.v[3])
      }});
    }
    float theta0 = acosf(clampf(d, -1.0f, 1.0f));
    float theta = theta0 * t;
    float sinTheta0 = sinf(theta0);
    float s0 = cosf(theta) - d * sinf(theta) / sinTheta0;
    float s1 = sinf(theta) / sinTheta0;
    return T3DQuat{{
      s0 * a.v[0] + s1 * b.v[0],
      s0 * a.v[1] + s1 * b.v[1],
      s0 * a.v[2] + s1 * b.v[2],
      s0 * a.v[3] + s1 * b.v[3]
    }};
  }

  inline T3DMat4x3 composeLocalMat(const T3DVec3 &pos, const T3DQuat &rot, const T3DVec3 &scale) {
    T3DVec3 xAxis = vec3Scale(quatRotateVec(rot, T3DVec3{{ 1, 0, 0 }}), scale.v[0]);
    T3DVec3 yAxis = vec3Scale(quatRotateVec(rot, T3DVec3{{ 0, 1, 0 }}), scale.v[1]);
    T3DVec3 zAxis = vec3Scale(quatRotateVec(rot, T3DVec3{{ 0, 0, 1 }}), scale.v[2]);

    T3DMat4x3 m{};
    m.m[0][0] = xAxis.v[0]; m.m[0][1] = xAxis.v[1]; m.m[0][2] = xAxis.v[2];
    m.m[1][0] = yAxis.v[0]; m.m[1][1] = yAxis.v[1]; m.m[1][2] = yAxis.v[2];
    m.m[2][0] = zAxis.v[0]; m.m[2][1] = zAxis.v[1]; m.m[2][2] = zAxis.v[2];
    m.m[3][0] = pos.v[0];   m.m[3][1] = pos.v[1];   m.m[3][2] = pos.v[2];
    return m;
  }

  inline T3DVec3 mat4x3TransformVec(const T3DMat4x3 &m, const T3DVec3 &v) {
    return T3DVec3{{
      m.m[0][0]*v.v[0] + m.m[1][0]*v.v[1] + m.m[2][0]*v.v[2],
      m.m[0][1]*v.v[0] + m.m[1][1]*v.v[1] + m.m[2][1]*v.v[2],
      m.m[0][2]*v.v[0] + m.m[1][2]*v.v[1] + m.m[2][2]*v.v[2]
    }};
  }

  inline T3DVec3 mat4x3TransformPoint(const T3DMat4x3 &m, const T3DVec3 &p) {
    T3DVec3 v = mat4x3TransformVec(m, p);
    return T3DVec3{{ v.v[0] + m.m[3][0], v.v[1] + m.m[3][1], v.v[2] + m.m[3][2] }};
  }

  inline T3DMat4x3 mat4x3Mul(const T3DMat4x3 &parent, const T3DMat4x3 &local) {
    T3DMat4x3 out{};
    for (int col = 0; col < 3; ++col) {
      T3DVec3 v{{ local.m[col][0], local.m[col][1], local.m[col][2] }};
      T3DVec3 r = mat4x3TransformVec(parent, v);
      out.m[col][0] = r.v[0]; out.m[col][1] = r.v[1]; out.m[col][2] = r.v[2];
    }
    T3DVec3 lp{{ local.m[3][0], local.m[3][1], local.m[3][2] }};
    T3DVec3 rp = mat4x3TransformPoint(parent, lp);
    out.m[3][0] = rp.v[0]; out.m[3][1] = rp.v[1]; out.m[3][2] = rp.v[2];
    return out;
  }

  inline T3DVec3 mat4x3InvTransformPoint(const T3DMat4x3 &m, const T3DVec3 &p) {
    T3DVec3 c0{{ m.m[0][0], m.m[0][1], m.m[0][2] }};
    T3DVec3 c1{{ m.m[1][0], m.m[1][1], m.m[1][2] }};
    T3DVec3 c2{{ m.m[2][0], m.m[2][1], m.m[2][2] }};
    T3DVec3 rel{{ p.v[0] - m.m[3][0], p.v[1] - m.m[3][1], p.v[2] - m.m[3][2] }};

    T3DVec3 c1xc2 = vec3Cross(c1, c2);
    float det = vec3Dot(c0, c1xc2);
    if (fabsf(det) < 1e-8f) return rel;

    float invDet = 1.0f / det;
    T3DVec3 r0 = vec3Scale(c1xc2, invDet);
    T3DVec3 r1 = vec3Scale(vec3Cross(c2, c0), invDet);
    T3DVec3 r2 = vec3Scale(vec3Cross(c0, c1), invDet);
    return T3DVec3{{ vec3Dot(r0, rel), vec3Dot(r1, rel), vec3Dot(r2, rel) }};
  }

  inline fm_vec3_t worldToObjLocal(P64::Object &obj, const fm_vec3_t &worldPos) {
    if (P64::Object *parent = obj.getParent()) {
      return obj.intoLocalSpace(worldToObjLocal(*parent, worldPos));
    }
    return obj.intoLocalSpace(worldPos);
  }
}

namespace P64::Script::C758CA5736A82562
{
  P64_DATA(
    [[P64::Name("Target Object")]]
    ObjectRef targetObj;
    [[P64::Name("Angle Coverage"), P64::Range(0, 360)]]
    float angleCoverage = 360.0f;
    [[P64::Name("Target Bones"), P64::Bitmask("0=Bone0, 1=Bone1, 2=Bone2, 3=Bone3, 4=Bone4, 5=Bone5, 6=Bone6, 7=Bone7, 8=Bone8, 9=Bone9, 10=Bone10, 11=Bone11, 12=Bone12, 13=Bone13, 14=Bone14, 15=Bone15")]]
    uint32_t targetBones = 0;
    [[P64::Name("Bone Forward Axis")]]
    fm_vec3_t boneForward = {0.0f, 0.0f, 1.0f};
    [[P64::Name("Turn Speed (0=Instant)"), P64::Min(0)]]
    float turnSpeed = 0.0f;
    [[P64::Name("Clamp Outside Coverage")]]
    bool clampOutside = true;
    T3DQuat prevBoneRot[MAX_CACHED_BONES];
    bool hasInit = false;
  );

  void init(Object& obj, Data *data)
  {
    auto *animModel = obj.getComponent<Comp::AnimModel>();
    if (!animModel || !animModel->skelMain.skeletonRef) return;

    const T3DChunkSkeleton *skelChunk = animModel->skelMain.skeletonRef;
    uint16_t count = (skelChunk->boneCount < MAX_CACHED_BONES) ? skelChunk->boneCount : MAX_CACHED_BONES;
    for (uint16_t i = 0; i < count; ++i) {
      data->prevBoneRot[i] = skelChunk->bones[i].rotation;
    }
    data->hasInit = true;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    auto *animModel = obj.getComponent<Comp::AnimModel>();
    if (!animModel || !animModel->skelMain.skeletonRef) return;

    T3DSkeleton &skel = animModel->skelMain;
    const T3DChunkSkeleton *skelChunk = skel.skeletonRef;
    uint16_t boneCount = skelChunk->boneCount;
    if (boneCount > MAX_CACHED_BONES) boneCount = MAX_CACHED_BONES;

    if (!data->hasInit) {
      for (uint16_t i = 0; i < boneCount; ++i) {
        data->prevBoneRot[i] = skelChunk->bones[i].rotation;
      }
      data->hasInit = true;
    }

    Object *target = data->targetObj.get();
    T3DVec3 targetModelPos{};
    bool hasTarget = (target != nullptr);

    if (hasTarget) {
      fm_vec3_t targetLocalMeters = worldToObjLocal(obj, target->pos);
      float invVScale = (animModel->vertexScale != 0.0f) ? (1.0f / animModel->vertexScale) : 1.0f;
      targetModelPos = T3DVec3{{
        targetLocalMeters.v[0] * invVScale,
        targetLocalMeters.v[1] * invVScale,
        targetLocalMeters.v[2] * invVScale
      }};
    }

    T3DVec3 localFwd = vec3Norm(T3DVec3{{
      data->boneForward.v[0],
      data->boneForward.v[1],
      data->boneForward.v[2]
    }});
    float maxHalfAngle = clampf(data->angleCoverage, 0.0f, 360.0f) * 0.5f * DEG_TO_RAD;

    T3DMat4x3 modelMats[MAX_CACHED_BONES]{};
    uint16_t maxDepth = 0;
    for (uint16_t i = 0; i < boneCount; ++i) {
      if (skelChunk->bones[i].depth > maxDepth) maxDepth = skelChunk->bones[i].depth;
    }

    bool anyChanged = false;
    for (uint16_t d = 0; d <= maxDepth; ++d) {
      for (uint16_t i = 0; i < boneCount; ++i) {
        if (skelChunk->bones[i].depth != d) continue;

        T3DBone &bone = skel.bones[i];
        bool isTargetBone = (i < 32) && ((data->targetBones & (1u << i)) != 0);

        if (isTargetBone) {
          // Anchor coverage cone to the bone's rest pose so it never drifts across frames
          T3DQuat restRot = skelChunk->bones[i].rotation;
          T3DQuat goalRot = restRot;

          if (hasTarget) {
            T3DVec3 targetInParent = targetModelPos;
            if (bone.parentIdx != 0xFFFF && bone.parentIdx < boneCount) {
              targetInParent = mat4x3InvTransformPoint(modelMats[bone.parentIdx], targetModelPos);
            }

            T3DVec3 toTarget = vec3Sub(targetInParent, bone.position);
            if (vec3Dot(toTarget, toTarget) > 1e-8f) {
              T3DVec3 desiredDir = vec3Norm(toTarget);
              T3DVec3 restFwd = vec3Norm(quatRotateVec(restRot, localFwd));

              float dotVal = clampf(vec3Dot(restFwd, desiredDir), -1.0f, 1.0f);
              float angle = acosf(dotVal);

              if (angle > maxHalfAngle) {
                if (!data->clampOutside || maxHalfAngle <= 1e-4f) {
                  desiredDir = restFwd;
                } else {
                  T3DVec3 perp = (dotVal < -0.9999f)
                    ? anyPerpUnit(restFwd)
                    : vec3Norm(vec3Sub(desiredDir, vec3Scale(restFwd, dotVal)));
                  desiredDir = vec3Norm(vec3Add(
                    vec3Scale(restFwd, cosf(maxHalfAngle)),
                    vec3Scale(perp, sinf(maxHalfAngle))
                  ));
                }
              }

              T3DQuat deltaQ = quatFromTwoVectors(restFwd, desiredDir);
              goalRot = quatNorm(quatMul(deltaQ, restRot));
            }
          }

          if (data->turnSpeed > 0.0f) {
            float alpha = clampf(data->turnSpeed * deltaTime, 0.0f, 1.0f);
            bone.rotation = quatSlerp(data->prevBoneRot[i], goalRot, alpha);
          } else {
            bone.rotation = goalRot;
          }

          data->prevBoneRot[i] = bone.rotation;
          bone.hasChanged = 1;
          anyChanged = true;
        }

        T3DMat4x3 localMat = composeLocalMat(bone.position, bone.rotation, bone.scale);
        if (bone.parentIdx != 0xFFFF && bone.parentIdx < boneCount) {
          modelMats[i] = mat4x3Mul(modelMats[bone.parentIdx], localMat);
        } else {
          modelMats[i] = localMat;
        }
      }
    }

    if (anyChanged) {
      t3d_skeleton_update(&skel);
    }
  }
}