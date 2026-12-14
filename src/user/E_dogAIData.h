#pragma once
#include "script/userScript.h"

namespace P64::User
{
  struct E_dogAIData
  {

    [[P64::Name("Player")]]
    ObjectRef player;
    [[P64::Name("Starting Life")]]
    float startLife = 10.0f;
    [[P64::Name("Hit Range")]]
    float hitRange = 3.0f;
    [[P64::Name("Damage Per Hit")]]
    float damage = 1.0f;

    float life = 0.0f;
  };
}
