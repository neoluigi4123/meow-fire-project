#pragma once
#include "script/userScript.h"

namespace P64::User
{
  struct E_dogAIData
  {

    [[P64::Name("Player")]]
    ObjectRef player;
    [[P64::Name("Initial Attack Delay")]]
    float initialAttackDelay = 0.5f;
    [[P64::Name("Starting Life")]]
    float startLife = 12.0f;
    [[P64::Name("Hit Range")]]
    float hitRange = 3.0f;
    [[P64::Name("Damage Per Hit")]]
    float damage = 1.0f;
    [[P64::Name("Player Knockback Speed")]]
    float playerKnockbackSpeed = 3.0f;
    [[P64::Name("Knockback Speed")]]
    float knockbackSpeed = 2.5f;
    [[P64::Name("Move Speed")]]
    float moveSpeed = 3.2f;
    [[P64::Name("Acceleration")]]
    float accel = 3.0f;

    // Seuils du flowchart exposés dans l'éditeur
    [[P64::Name("Roam Threshold")]]
    float roamThreshold = 2.5f;
    [[P64::Name("Attack Threshold")]]
    float attackThreshold = 0.6f;

    // Énergie du chien : 0 = calme (enchaîne peu), 1 = énergique (relance souvent)
    [[P64::Name("Min Energy"), P64::Range(0, 1)]]
    float minEnergy = 0.0f;
    [[P64::Name("Max Energy"), P64::Range(0, 1)]]
    float maxEnergy = 1.0f;

    // État interne
    float hitCooldown = 0.0f;
    float life = 0.0f;
    bool attacking = false;
    float attackStartCooldown = 0.0f;

    float roomX = 0.0f;
    float roomZ = 0.0f;

    // Roam
    float roaming = 0.0f; // Timer de roaming (comparé à roamThreshold)
    float roamTargetX = 0.0f;
    float roamTargetZ = 0.0f;
    float roamStepTimer = 0.0f; // Évite de rester bloqué sur un point de roam
    float approachTimer = 0.0f; // Limite le temps de poursuite avant de repasser en roam

    // Attaque / Stun
    float attackCooldown = 0.0f; // Temps de charge/préparation pendant l'attaque (> attackThreshold)
    float attackImpactTimer = 0.0f; // Délai avant l'impact de l'attaque
    bool attackImpactPending = false; // Attaque en attente de son impact
    float engageCooldown = 0.0f; // Cooldown de récupération (doit être vide pour engager)
    float stunTimer = 0.0f;
    int comboCount = 0;

    float yaw = 0.0f;
    float chainChance = 0.0f; // Calculé depuis l'énergie dans init()
    float animAccum = 0.0f;
  };
}