#include "script/userScript.h"
#include "assets/assetManager.h"
#include "scene/components/animModel.h"
#include "scene/components/model.h"
#include "renderer/material.h"

namespace P64::Script::C01006F913F5ED58
{
  P64_DATA(
    [[P64::Name("Texture 1")]]
    AssetRef<sprite_t> texture1;
    [[P64::Name("Texture 2")]]
    AssetRef<sprite_t> texture2;
    [[P64::Name("Texture 3")]]
    AssetRef<sprite_t> texture3;
    [[P64::Name("Interval (s)"), P64::Min(0)]]
    float interval = 0.1f;
    [[P64::Name("Placeholder Slot"), P64::Range(0, 7)]]
    uint8_t placeholderSlot = 0;

    // Runtime values
    uint8_t frame = 0;
    bool started = false;
    float timer = 0.0f;
  );

  constexpr uint8_t FRAME_COUNT = 3;

  static uint32_t getTextureIndex(const Data *data, uint8_t frame)
  {
    const AssetRef<sprite_t>* textures[FRAME_COUNT] = {
      &data->texture1, &data->texture2, &data->texture3
    };
    return reinterpret_cast<uint32_t>(textures[frame]->ptr);
  }

  static void setTexture(P64::Renderer::MaterialInstance& material, uint8_t slot, uint16_t assetIdx)
  {
    auto *placeholder = material.getPlaceholder(slot);
    if (!placeholder ||
        placeholder->tile.phType != P64::Renderer::Material::Tile::PlaceholderType::FULL)
      return;

    placeholder->tile.setTexture(assetIdx);
    placeholder->update();
  }

  static void applyFrame(Object& obj, const Data *data)
  {
    const uint32_t assetIdx = getTextureIndex(data, data->frame);
    if (!AssetManager::getByIndex(assetIdx)) return;

    for (uint32_t i = 0; auto *model = obj.getComponent<P64::Comp::Model>(i); ++i)
      setTexture(model->getMatInstance(), data->placeholderSlot, assetIdx);

    for (uint32_t i = 0; auto *animModel = obj.getComponent<P64::Comp::AnimModel>(i); ++i)
      setTexture(animModel->getMatInstance(), data->placeholderSlot, assetIdx);
  }

  void init(Object& obj, Data *data)
  {
    for (uint8_t i = 0; i < FRAME_COUNT; ++i)
      AssetManager::getByIndex(getTextureIndex(data, i));
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (!data->started)
    {
      data->started = true;
      applyFrame(obj, data);
      return;
    }

    data->timer += deltaTime;
    if (data->timer < data->interval) return;

    data->timer -= data->interval;
    if (data->timer >= data->interval) data->timer = 0.0f;

    data->frame = (data->frame + 1) % FRAME_COUNT;
    applyFrame(obj, data);
  }
}
