// CharacterData.h
#pragma once
#include "script/userScript.h"


    inline float gPlayerX = 0.0f;
    inline float gPlayerZ = 0.0f;
    inline float gPlayerYaw = 0.0f;
    inline P64::Object* gPlayerObj = nullptr;
    inline int gPlayerAttack = 0;

    // Damage waiting to be applied to the player. Enemies add to it: gPlayerDamage += 1;
    // The player removes it from its life and sets it back to 0 every frame.
    inline int gPlayerDamage = 0;

    // Set to false to freeze the player (no input, no movement), e.g. during a floor change fade.
    // Whoever sets it to false is responsible for setting it back to true.
    inline bool gPlayerMovable = true;

namespace P64::User
{
    struct CharacterData
    {
        [[P64::Name("Speed")]]
        float speed = 2.5f;
        [[P64::Name("Max Stick Value")]]
        float stickMax = 80.0f;
        [[P64::Name("Impact Impulse")]]
        float squashImpulse = 2.0f;
        [[P64::Name("Spring Stiffness")]]
        float stretchStiffness = 220.0f;
        [[P64::Name("Spring Damping")]]
        float stretchDamping = 12.0f;
        [[P64::Name("Motion Stretch")]]
        float motionStretch = 0.03f;
        [[P64::Name("Acceleration")]]
        float accel = 4.0f;
        [[P64::Name("Friction")]]
        float friction = 2.0f;
        [[P64::Name("Turn Speed")]]
        float turnSpeed = 8.0f;
        [[P64::Name("zoomies boost")]]
        float zoomiesBoost = 1.25f;
        [[P64::Name("max zoomies speed")]]
        float maxZoomiesSpeed = 7.5f;
        // In zoomies, no damage above this fraction of the max zoomies speed (0.8 = 80%)
        [[P64::Name("zoomies invincibility threshold"), P64::Range(0, 1)]]
        float zoomiesInvincibilityThreshold = 0.8f;
        [[P64::Name("bounce steer lock")]]
        float bounceSteerLock = 0.18f;
        [[P64::Name("Enemy Knockback Speed")]]
        float enemyKnockback = 8.0f;
        [[P64::Name("Starting Life")]]
        int32_t startLife = 10;

        int32_t life = 0;

        float knockbackTimer = 0.0f;
        float bounceLockTimer = 0.0f;
        float bounceCooldown = 0.0f;
        fm_vec3_t baseScale;
        float x_stretch;
        float y_stretch;
        float z_stretch;
        float x_stretch_vel = 0.0f;
        float y_stretch_vel = 0.0f;
        float z_stretch_vel = 0.0f;
        float prevHorizSpeed = 0.0f;
        float prevVertSpeed = 0.0f;
        float velX = 0.0f;
        float velZ = 0.0f;
        // Read by props (Prop.cpp): the speed we tried to move at this frame,
        // and the speed the stick asks for (stays up even when a prop blocks us)
        float moveVelX = 0.0f;
        float moveVelZ = 0.0f;
        float wishVelX = 0.0f;
        float wishVelZ = 0.0f;
        float curYaw = 0.0f;
        int attack = 0;
        [[P64::Name("zoomies mode")]]
        bool zoomies = false;
        [[P64::Name("perk")]]
        [[P64::Range(1,3)]]
        uint8_t perk = 1;
    };
}