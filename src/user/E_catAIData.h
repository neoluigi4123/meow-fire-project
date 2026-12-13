#pragma once
#include "script/userScript.h"

namespace P64::User
{
  struct E_catAIData
  {
    // Other scripts can access this via 'obj->getScriptData<User::E_catAIData>()'.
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
    float startLife = 5.0f;
    [[P64::Name("Hit Range")]]
    float hitRange = 3.0f;
    [[P64::Name("Damage Per Hit")]]
    float damage = 1.0f;

    [[P64::Group("AI"), P64::Name("moveSpeed")]]
    float moveSpeed = 0.0f;
    [[P64::Name("Patrol speed")]]
    float patrolSpeed = 0.0f;
    [[P64::Name("Dash speed")]]
    float dashSpeed = 0.0f;
    [[P64::Name("Turn speed")]]
    float turnSpeed = 0.0f;
    [[P64::Name("Aggro range")]]
    float aggroRange = 0.0f;
    [[P64::Name("Lose Range")]]
    float loseRange = 0.0f;
    [[P64::Name("Stop distance")]]
    float stopDist = 0.0f;
    [[P64::Name("Patrol radius")]]
    float patrolRadius = 0.0f;
    [[P64::Name("Model yaw offset")]]
    float modelYawOffset = 0.0f;


    float homeX = 0.0f;
    float homeZ = 0.0f;
    float targetX = 0.0f;
    float targetZ = 0.0f;
    float dirX = 0.0f;
    float dirZ = 0.0f;
    float yaw = 0.0f;
    float stateTimer = 0.0f;
    float hitCooldown = 0.0f;
    int aiPhase = 0;
    uint32_t rngState = 1;

    uint8_t behavior = 0;
    float life = 0.0f;
  };
}
