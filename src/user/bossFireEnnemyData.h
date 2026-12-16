#pragma once
#include "script/userScript.h"

namespace P64::User
{
  struct bossFireEnnemyData
  {
    // Other scripts can access this via 'obj->getScriptData<User::bossFireEnnemyData>()'.
    // Methods can be added too, but no constructors, destructors or virtual functions.

    // Put your arguments and runtime values bound to an object here.
    // If you need them to show up in the editor, add a [[P64::Name("...")]] attribute.
    //
    // Types that can be set in the editor:
    // - uint8_t, int8_t, uint16_t, int16_t, uint32_t, int32_t
    // - float
    // - bool (checkbox)
    // - color_t (color picker, default e.g. `color_t tint = {255, 0, 0, 255};`)
    // - fm_vec3_t, fm_quat_t
    // - AssetRef<sprite_t>
    // - ObjectRef
    //
    // For numbers you can add [[P64::Range(0, 10)]] to edit them as a slider,
    // or [[P64::Min(0)]] / [[P64::Max(10)]] to only clamp the entered value.
    //
    // For unsigned integers (uint8_t/uint16_t/uint32_t) you can add a
    // [[P64::Bitmask("0=Fire, 1=Water, 2=Earth")]] attribute to edit them as a
    // named multi-select of bits instead of a plain number.
    //
    // [[P64::Group("Your Name")]] puts this and all following members into a group.
    // Until the next or an empty group ends it.
    //
    // Other types can be used but are not exposed in the editor.
    [[P64::Name("Player")]]
    ObjectRef player;
    [[P64::Name("Starting Life")]]
    float startLife = 10.0f;
    [[P64::Name("Hit Range")]]
    float hitRange = 2.5f;
    [[P64::Name("Zoomies Gauge Reward"), P64::Range(0, 1)]]
    float zoomiesReward = 1.0f;
    [[P64::Name("Damage Per Hit")]]
    float damage = 1.0f;

    [[P64::Group("Phase 2"), P64::Name("Min Burst Delay")]]
    float minBurstDelay = 2.0f;
    [[P64::Name("Max Burst Delay")]]
    float maxBurstDelay = 5.0f;
    [[P64::Name("Min Burst Count")]]
    int32_t minBurstCount = 2;
    [[P64::Name("Max Burst Count")]]
    int32_t maxBurstCount = 5;
    [[P64::Name("Spawn Interval")]]
    float spawnInterval = 2.5f;
    [[P64::Name("Room Min X")]]
    float roomMinX = -4.0f;
    [[P64::Name("Room Max X")]]
    float roomMaxX = 4.0f;
    [[P64::Name("Room Min Z")]]
    float roomMinZ = -4.0f;
    [[P64::Name("Room Max Z")]]
    float roomMaxZ = 4.0f;
    [[P64::Group("")]]

    float life = 0.0f;
    float spawnTimer = 0.0f;
  };
}
