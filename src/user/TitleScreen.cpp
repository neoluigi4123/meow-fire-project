#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "GameManagerData.h"

namespace P64::Script::CAAEBE243890DE71
{
  enum BTNType : uint8_t
  {
    BTN_START = 0,      // Scene 5 is tutorial followed by game loop
    BTN_STAFF_ROLL = 1, // Scene 3 is staff roll
    BTN_COUNT
  };

  P64_DATA(
    float stickMax = 0.0f;
    int8_t selectionID = 0;
    bool stickNeutral = 1;
  );

  void init(Object& obj, Data *data)
  {
    if (data->stickMax <= 0.0f) data->stickMax = 80.0f;
    data->stickNeutral = 1;
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    // Get stick angle
    auto inp = joypad_get_inputs(JOYPAD_PORT_1);
    float sy = inp.stick_y / data->stickMax;

    if (data->stickNeutral)
    {
      if (sy < -0.5f) // Stick down -> move down the list
      {
        data->selectionID += 1;
        data->stickNeutral = false;
      }
      else if (sy > 0.5f) // Stick up -> move up the list
      {
        data->selectionID -= 1;
        data->stickNeutral = false;
      }
    }
    else if (sy > -0.25f && sy < 0.25f) // Wait until stick returns near neutral
    {
      data->stickNeutral = true;
    }

    // Wrap around if out of bounds
    if (data->selectionID >= BTN_COUNT) data->selectionID = 0;
    if (data->selectionID < 0) data->selectionID = BTN_COUNT - 1;

    // Check if button A is pressed to enter scene transition
    auto btns = joypad_get_buttons_pressed(JOYPAD_PORT_1);
    if (btns.a)
    {
      switch (data->selectionID)
      {
        case BTN_START:
          SceneManager::load(User::gHasPlayedGameThisSession ? 1 : 5);
          break;
        case BTN_STAFF_ROLL:
          SceneManager::load(3);
          break;
      }
    }
  }

  void draw(Object& obj, Data *data, float deltaTime)
  {
    DrawLayer::use2D();
    rdpq_sync_pipe();

    const int screenW = display_get_width();
    const int screenH = display_get_height();

    const int btnWidth   = 140;
    const int btnHeight  = 32;
    const int btnSpacing = 12;
    const int border     = 3;

    const int totalHeight = BTN_COUNT * btnHeight + (BTN_COUNT - 1) * btnSpacing;
    const int startX = (screenW - btnWidth) / 2;
    const int startY = (screenH - totalHeight) / 2;

    // Enter RDP fill mode once before drawing rectangles
    rdpq_set_mode_fill({70, 200, 100, 255});

    for (int8_t i = 0; i < BTN_COUNT; ++i)
    {
      const int x0 = startX;
      const int y0 = startY + i * (btnHeight + btnSpacing);
      const int x1 = x0 + btnWidth;
      const int y1 = y0 + btnHeight;

      // Highlight the selected button with a yellow border
      if (i == data->selectionID)
      {
        rdpq_set_fill_color({255, 255, 0, 255}); // Yellow
        rdpq_fill_rectangle(x0 - border, y0 - border, x1 + border, y1 + border);
      }

      // Draw the button body
      rdpq_set_fill_color({70, 200, 100, 255}); // Green
      rdpq_fill_rectangle(x0, y0, x1, y1);
    }

    DrawLayer::useDefault();
  }
}