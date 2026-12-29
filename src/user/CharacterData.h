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
    inline float gPlayerKnockbackX = 0.0f;
    inline float gPlayerKnockbackZ = 0.0f;

    // Set to false to freeze the player (no input, no movement), e.g. during a floor change fade.
    // Whoever sets it to false is responsible for setting it back to true.
    inline bool gPlayerMovable = true;

    // Zoomies gauge points waiting to be given to the player. Fires add to it when put out: gZoomiesGaugeGain += 0.25f;
    // The player adds it to its gauge (times its gauge fill rate) and sets it back to 0 every frame.
    inline float gZoomiesGaugeGain = 0.0f;

    // Non-fire enemies killed since the last frame. Enemies add to it when they die: gEnemyKills++;
    // The player turns each kill into gauge with its "zoomies gauge per enemy kill" value, then resets it.
    inline int gEnemyKills = 0;

    // Multiplier on all damage the player deals (punch, water spill, zoomies bounce), from the attack damage perk.
    // Enemies use it like this: data->life -= data->damage * gPlayerDamageFactor;
    inline float gPlayerDamageFactor = 1.0f;

    // Difficulty meter, 0 is arbitrary, will contain the value of rooms per seconds.
    inline float gPlayerDifficultyFactor = 1.0f;

    // Small fires set it to true when the player touches them. The player sets it on fire (or restarts its burn timer), then resets it.
    inline bool gPlayerIgnite = false;
    // True while the player is on fire, for the fire effect around the cat.
    inline bool gPlayerOnFire = false;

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
        [[P64::Name("zoomies gauge"), P64::Range(0, 1)]]
        float zoomiesGauge = 0.0f; // 0 to 1 (empty to full gauge)
        [[P64::Name("zoomies gauge decay speed")]]
        float zoomiesGaugeDecaySpeed = 0.1f; // how fast the gauge decays in zoomies mode
        // Gauge given per non-fire enemy killed (cat, dog...). Keep it below the fires' reward
        [[P64::Name("zoomies gauge per enemy kill"), P64::Range(0, 1)]]
        float zoomiesGaugePerKill = 0.1f;
        // Life lost per second while on fire (not in zoomies)
        [[P64::Name("burn damage per second")]]
        float burnDamagePerSec = 3.0f;
        [[P64::Name("burn min duration (s)")]]
        float burnMinTime = 2.0f;
        [[P64::Name("burn max duration (s)")]]
        float burnMaxTime = 3.0f;

        float burnTimer = 0.0f;
        float burnDamageAcc = 0.0f;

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

        // attack cooldown & AoE water target
        float attackCooldown = 0.0f;
        float spillPosX = 0.0f;
        float spillPosZ = 0.0f;

        // bounce combo counter
        int bounceCombo = 0;
        float bounceComboTimer = 0.0f;

        // Perks: multipliers on a stat. Each level of a perk applies its multiplier once:
        //   value = baseline * multiplier^level, then clamped between min and max.
        // Give a perk with e.g. data->perkSpeedLevel++;
        [[P64::Group("Perk: gauge fill rate"), P64::Name("level"), P64::Min(0)]]
        int32_t perkGaugeFillLevel = 0;
        [[P64::Name("baseline")]]
        float gaugeFillBase = 1.0f;
        [[P64::Name("multiplier per level")]]
        float gaugeFillMult = 1.5f;
        [[P64::Name("min")]]
        float gaugeFillMin = 0.5f;
        [[P64::Name("max")]]
        float gaugeFillMax = 3.0f;

        [[P64::Group("Perk: movement speed"), P64::Name("level"), P64::Min(0)]]
        int32_t perkSpeedLevel = 0;
        [[P64::Name("baseline")]]
        float speedPerkBase = 1.0f;
        [[P64::Name("multiplier per level")]]
        float speedPerkMult = 1.1f;
        [[P64::Name("min")]]
        float speedPerkMin = 0.5f;
        [[P64::Name("max")]]
        float speedPerkMax = 1.5f;

        [[P64::Group("Perk: attack delay"), P64::Name("level"), P64::Min(0)]]
        int32_t perkAttackDelayLevel = 0;
        [[P64::Name("baseline")]]
        float attackDelayBase = 1.0f;
        [[P64::Name("multiplier per level")]]
        float attackDelayMult = 0.5f;
        [[P64::Name("min")]]
        float attackDelayMin = 0.25f;
        [[P64::Name("max")]]
        float attackDelayMax = 1.0f;

        [[P64::Group("Perk: attack damage"), P64::Name("level"), P64::Min(0)]]
        int32_t perkDamageLevel = 0;
        [[P64::Name("baseline")]]
        float damagePerkBase = 1.0f;
        [[P64::Name("multiplier per level")]]
        float damagePerkMult = 1.25f;
        [[P64::Name("min")]]
        float damagePerkMin = 0.5f;
        [[P64::Name("max")]]
        float damagePerkMax = 3.0f;
        [[P64::Group("")]]

        // Final perk values, computed every frame from the fields above
        float gaugeFillRate = 1.0f;
        float moveSpeedFactor = 1.0f;
        float attackDelayFactor = 1.0f;
        float damageFactor = 1.0f;
        
        [[P64::Group("")]]
        [[P64::Name("zoomies mode")]]
        bool zoomies = false;
        // 1 = basic punch, 2 = spill water
        [[P64::Name("current attack"), P64::Range(1,2)]]
        uint8_t currentAttack = 1;

        // Difficulty variables
        int32_t prevRoomX = 0;
        int32_t prevRoomZ = 0;
        bool roomInitialized = false;
        float roomRate = 0.0f;

        uint16_t fireFxId = 0;
        bool fireFxPending = false;
    };
}