#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "bitmapTextData.h"

namespace
{
  enum class CreditRole : uint8_t { TeamTitle, SectionHeader, Name, Role, Ending };

  struct CreditEntry {
    const char* text;
    CreditRole role;
    float spacingAfter;
  };

  constexpr CreditEntry CREDITS[] = {
    { "The Hachimi Fire Moew Team", CreditRole::TeamTitle, 32.0f },

    { "Neo", CreditRole::Name, 4.0f },
    { "Lead Developper - Tech Lead - Polish - Art - 3D Modeling - Ennemy AI - BGM - SFX - UI/UX",
      CreditRole::Role, 24.0f },

    { "Thecoolsun", CreditRole::Name, 4.0f },
    { "Procedural Generation - UI/UX - Combat system",
      CreditRole::Role, 24.0f },

    { "Poutrashkov", CreditRole::Name, 4.0f },
    { "3C/Gameplay - Ennemy AI - UI/UX - Troll - The staff rolls you are reading",
      CreditRole::Role, 36.0f },

    { "Playtesters", CreditRole::SectionHeader, 14.0f },
    { "Poiboy",             CreditRole::Name, 8.0f },
    { "Neo's sister",       CreditRole::Name, 8.0f },
    { "Bauko.",             CreditRole::Name, 8.0f },
    { "Bocboc8",            CreditRole::Name, 8.0f },
    { "Alouki",             CreditRole::Name, 8.0f },
    { "Krystal",            CreditRole::Name, 8.0f },
    { "Harturionmensque",   CreditRole::Name, 8.0f },
    { "Theproule",          CreditRole::Name, 8.0f },
    { "Octa",               CreditRole::Name, 8.0f },
    { "RoyalCheddar Prime", CreditRole::Name, 36.0f },

    { "Framework", CreditRole::SectionHeader, 14.0f },
    { "Reality Development Kit (libDragon)", CreditRole::Name, 10.0f },
    { "Tiny3D",                              CreditRole::Name, 10.0f },
    { "Pyrite64",                            CreditRole::Name, 36.0f },

    { "Poiboy", CreditRole::Name, 4.0f },
    { "Built a full endpoint on his personnal server to run many playtests, skipping per-user control configuration and installation",
      CreditRole::Role, 36.0f },

    { "Special Thanks To", CreditRole::SectionHeader, 14.0f },
    { "Nico Sinban",           CreditRole::Name, 10.0f },
    { "Cyrb",                  CreditRole::Name, 10.0f },
    { "Playtesters",           CreditRole::Name, 10.0f },
    { "The N64Brew Community", CreditRole::Name, 44.0f },

    { "Thanks for playing - Kitty Cat Taken Away by the Fireman to Put Out Fire", CreditRole::Ending, 24.0f },
    { "The Hachimi Fire Moew Team", CreditRole::Ending, 24.0f },
  };

  void getStyle(CreditRole role, color_t& outColor, float& outScale) {
    switch (role) {
      case CreditRole::TeamTitle:     outColor = RGBA32(255, 215, 80, 255);  outScale = 1.5f;  break;
      case CreditRole::SectionHeader: outColor = RGBA32(110, 220, 255, 255); outScale = 1.25f; break;
      case CreditRole::Role:          outColor = RGBA32(195, 205, 225, 255); outScale = 1.0f;  break;
      case CreditRole::Ending:        outColor = RGBA32(255, 215, 80, 255);  outScale = 1.25f; break;
      default:                        outColor = RGBA32(255, 255, 255, 255); outScale = 1.0f;  break;
    }
  }

  constexpr float SIDE_MARGIN = 14.0f;
}

namespace P64::Script::CC1C0ABCF3C8035E
{
  P64_DATA(
    float scrollSpeed = 28.0f;
    float scrollY;
    float endY;
    bool finished;
  );

  void init(Object& obj, Data* data) {
    data->scrollY  = (float)display_get_height() - 16.0f;
    data->endY     = data->scrollY + 200.0f;
    data->finished = false;
  }

  void update(Object& obj, Data* data, float deltaTime) {
    if (data->finished) return;

    auto held    = joypad_get_buttons_held(JOYPAD_PORT_1);
    auto pressed = joypad_get_buttons_pressed(JOYPAD_PORT_1);

    float mult = (held.a || held.d_down) ? 3.5f : 1.0f;
    data->scrollY -= data->scrollSpeed * mult * deltaTime;

    if (data->endY < -16.0f || pressed.start || pressed.b) {
      data->finished = true;
      // Charger ta scène d'écran titre ici
    }
  }

  void draw(Object& obj, Data* data, float deltaTime) {
    if (data->finished) SceneManager::load(2);
    if (!BitmapText::begin()) return;

    float maxW = (float)display_get_width() - (SIDE_MARGIN * 2.0f);
    float y = data->scrollY;

    for (const auto& entry : CREDITS) {
      color_t col;
      float scale;
      getStyle(entry.role, col, scale);

      y += BitmapText::drawWrapped(entry.text, SIDE_MARGIN, y, maxW, scale, col);
      y += entry.spacingAfter;
    }

    data->endY = y;
    BitmapText::end();
  }
}
