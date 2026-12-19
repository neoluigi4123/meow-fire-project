#pragma once
#include "script/userScript.h"

namespace BitmapText
{
  enum class Align : uint8_t { Left, Center, Right };

  // À appeler dans draw() avant/après vos textes
  bool begin();
  void end();

  // Texte sur une ligne (idéal pour HUD, PV, score, menus)
  void drawLine(
    const char* text,
    float x,
    float y,
    float scale = 1.0f,
    color_t color = RGBA32(255, 255, 255, 255),
    Align align = Align::Left,
    float boxWidth = 0.0f,
    bool dropShadow = true
  );

  // Texte avec retour à la ligne automatique (retourne la hauteur dessinée)
  float drawWrapped(
    const char* text,
    float x,
    float y,
    float maxWidth,
    float scale = 1.0f,
    color_t color = RGBA32(255, 255, 255, 255),
    Align align = Align::Center,
    bool dropShadow = true
  );
}