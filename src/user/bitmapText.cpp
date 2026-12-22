#include "script/userScript.h"
#include "renderer/drawLayer.h"
#include "bitmapTextData.h"
#include <algorithm>
#include <cstring>

namespace
{
  struct FontConfig {
    sprite_t* sprite = nullptr;
    int glyphWidth   = 8;
    int glyphHeight  = 8;
    int columns      = 16;
    int firstChar    = 32;
    int advanceX     = 8;
    int lineGapY     = 4;
  };

  FontConfig g_font{};

  void drawSlice(
    const char* text, int len,
    float x, float y,
    float scale, color_t color,
    BitmapText::Align align, float boxWidth, bool dropShadow
  ) {
    if (!g_font.sprite || !text || len <= 0) return;

    float stepX = g_font.advanceX * scale;
    float lineW = len * stepX;

    if (align != BitmapText::Align::Left && boxWidth <= 0.0f) {
      boxWidth = (float)display_get_width();
    }

    float startX = x;
    if (align == BitmapText::Align::Center)     startX = x + (boxWidth - lineW) * 0.5f;
    else if (align == BitmapText::Align::Right) startX = x + (boxWidth - lineW);

auto renderPass = [&](float offX, float offY, color_t col) {
      if (g_font.glyphWidth <= 0 || g_font.glyphHeight <= 0) return;

      int cols = std::max(1, g_font.columns);
      if (cols * g_font.glyphWidth > g_font.sprite->width) {
        cols = std::max(1, g_font.sprite->width / g_font.glyphWidth);
      }

      rdpq_set_prim_color(col);
      for (int i = 0; i < len; ++i) {
        unsigned char ch = (unsigned char)text[i];
        if (ch <= ' ') continue;

        int idx = (int)ch - g_font.firstChar;
        if (idx < 0) continue;

        int s0 = (idx % cols) * g_font.glyphWidth;
        int t0 = (idx / cols) * g_font.glyphHeight;
        if (s0 + g_font.glyphWidth  > g_font.sprite->width)  continue;
        if (t0 + g_font.glyphHeight > g_font.sprite->height) continue;

        rdpq_blitparms_t parms{};
        parms.s0      = s0;
        parms.t0      = t0;
        parms.width   = g_font.glyphWidth;
        parms.height  = g_font.glyphHeight;
        parms.scale_x = scale;
        parms.scale_y = scale;
        rdpq_sprite_blit(g_font.sprite, startX + i * stepX + offX, y + offY, &parms);
      }
    };

    if (dropShadow) {
      renderPass(1.0f, 1.0f, RGBA32(0, 0, 0, 190));
    }
    renderPass(0.0f, 0.0f, color);
  }
}

namespace P64::Script::C1D272056E278C10
{
  P64_DATA(
    [[P64::Name("fontSprite")]]
    AssetRef<sprite_t> fontSprite; // Glisser font.ia4.png ici dans l'Inspector
    int glyphWidth  = 8;
    int glyphHeight = 8;
    int columns     = 16;
    int firstChar   = 32;
    int advanceX    = 8;
    int lineGapY    = 4;
  );

void init(Object& obj, Data* data) {
    g_font.sprite      = data->fontSprite.get();
    g_font.glyphWidth  = data->glyphWidth;
    g_font.glyphHeight = data->glyphHeight;
    g_font.columns     = data->columns;
    g_font.firstChar   = data->firstChar;
    g_font.advanceX    = data->advanceX;
    g_font.lineGapY    = data->lineGapY;

    if (g_font.sprite) {
      debugf("[BitmapText] PNG charge : %dx%d px\n", g_font.sprite->width, g_font.sprite->height);
    }
  }

  void destroy(Object& obj, Data* data) {
    if (g_font.sprite == data->fontSprite.get()) {
      g_font.sprite = nullptr;
    }
  }
}

namespace BitmapText
{
  bool begin() {
    if (!g_font.sprite) return false;

    P64::DrawLayer::use2D();
    rdpq_set_mode_standard();
    rdpq_mode_filter(FILTER_POINT);
    rdpq_mode_combiner(RDPQ_COMBINER_TEX_FLAT);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    return true;
  }

  void end() {
    P64::DrawLayer::useDefault();
  }

  void drawLine(
    const char* text, float x, float y,
    float scale, color_t color, Align align, float boxWidth, bool dropShadow
  ) {
    if (!text) return;
    drawSlice(text, (int)std::strlen(text), x, y, scale, color, align, boxWidth, dropShadow);
  }

  float drawWrapped(
    const char* text, float x, float y, float maxWidth,
    float scale, color_t color, Align align, bool dropShadow
  ) {
    if (!text) return 0.0f;

    float screenH = (float)display_get_height();
    float stepX   = g_font.advanceX * scale;
    float lineH   = g_font.glyphHeight * scale + g_font.lineGapY;
    int maxChars  = std::max(1, (int)(maxWidth / stepX));

    float curY = y;
    const char* p = text;

    while (*p != '\0') {
      while (*p == ' ') ++p;
      if (*p == '\0') break;

      int take = (int)std::strlen(p);
      if (take > maxChars) {
        int split = maxChars;
        while (split > 0 && p[split] != ' ') --split;
        take = (split > 0) ? split : maxChars;
      }

      int drawLen = take;
      while (drawLen > 0 && p[drawLen - 1] == ' ') --drawLen;

      if (curY + lineH > -8.0f && curY < screenH + 8.0f) {
        drawSlice(p, drawLen, x, curY, scale, color, align, maxWidth, dropShadow);
      }

      curY += lineH;
      p += take;
    }

    return curY - y;
  }
}