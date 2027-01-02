#include "script/userScript.h"
#include "scene/sceneManager.h"
#include "audio/audioManager.h"
#include "CharacterData.h"
#include "levelHandlerData.h"
#include "EndScreenData.h"
#include <cmath>

namespace P64::Script::C91313F286B5E1B1
{
  enum Track : uint8_t { TRACK_NONE, TRACK_INGAME_LOOP, TRACK_BOSS_FIGHT_LOOP, TRACK_BOSS_CLEAR_PERK_LOOP };

  constexpr float INGAME_FADE_TIME = 0.3f; // ingame A <-> B swap

  P64_DATA(
    [[P64::Name("Volume"), P64::Range(0, 1)]]
    float volume = 1.0f;

    Audio::Handle music;
    Audio::Handle ingameBLoop; // plays along with ingame A, muted outside of zoomies
    float ingameBMix = 0.0f; // 0 = ingame A, 1 = ingame B
    uint8_t track = 0; // TRACK_NONE
    int8_t bossClearFloor = -1;
  );

  static Audio::Handle playSong(uint32_t assetIdx, float volume, bool loop = true)
  {
    auto *song = (wav64_t*)AssetManager::getByIndex(assetIdx);
    wav64_set_loop(song, loop);
    Audio::Handle handle = AudioManager::play2D(song);
    handle.setVolume(volume);
    return handle;
  }

  static void stopMusic(Data *data)
  {
    data->music.stop();
    data->ingameBLoop.stop();
    data->music = {};
    data->ingameBLoop = {};
  }

  static void playTrack(Data *data, uint8_t track)
  {
    stopMusic(data);
    data->track = track;

    switch (track)
    {
      case TRACK_INGAME_LOOP:
        // Both songs have the same length, started together they stay in sync
        data->ingameBMix = 0.0f;
        data->music = playSong("Audio/Songs/ingame_A_loop.wav64"_asset, data->volume);
        data->ingameBLoop = playSong("Audio/Songs/ingame_B_loop.wav64"_asset, 0.0f);
        break;
      case TRACK_BOSS_FIGHT_LOOP:       data->music = playSong("Audio/Songs/boss_fight_loop.wav64"_asset, data->volume); break;
      case TRACK_BOSS_CLEAR_PERK_LOOP:  data->music = playSong("Audio/Songs/boss_clear_perk_loop.wav64"_asset, data->volume); break;
      default: break;
    }
  }

  static bool playerInZoomies()
  {
    if (!gPlayerObj) return false;
    auto *playerData = gPlayerObj->getScriptData<User::CharacterData>();
    return playerData && playerData->zoomies;
  }

  // Only used in the game scene
  static void updateGameMusic(Object &obj, Data *data, float deltaTime)
  {
    uint8_t floor = User::gCurrentFloor;

    // The boss clear song plays from the boss defeat until the next floor change
    if (data->bossClearFloor >= 0 && data->bossClearFloor != floor) data->bossClearFloor = -1;
    if (data->track == TRACK_BOSS_FIGHT_LOOP && User::isFloorBossDefeated(floor)) data->bossClearFloor = (int8_t)floor;

    uint8_t wanted = TRACK_INGAME_LOOP;
    if (data->bossClearFloor >= 0) wanted = TRACK_BOSS_CLEAR_PERK_LOOP;
    else if (User::gPlayerInBossRoom && !User::isFloorBossDefeated(floor)) wanted = TRACK_BOSS_FIGHT_LOOP;

    if (wanted != data->track) playTrack(data, wanted);
    if (data->track != TRACK_INGAME_LOOP) return;

    float target = playerInZoomies() ? 1.0f : 0.0f;
    float step = deltaTime / INGAME_FADE_TIME;
    if (data->ingameBMix < target) data->ingameBMix = std::fmin(data->ingameBMix + step, target);
    else data->ingameBMix = std::fmax(data->ingameBMix - step, target);

    data->music.setVolume(data->volume * (1.0f - data->ingameBMix));
    data->ingameBLoop.setVolume(data->volume * data->ingameBMix);
  }

  void init(Object& obj, Data *data)
  {
    switch (obj.getScene().getId())
    {
      case "TitleScreen"_scene:
      case "Staff Rolls"_scene:   data->music = playSong("Audio/Songs/title_screen_loop.wav64"_asset, data->volume); break;
      case "SplashScreen"_scene: data->music = playSong("Audio/Songs/intro_jingle.wav64"_asset, data->volume, false); break;
      case "IntroSlideShow"_scene: data->music = playSong("Audio/Songs/cinematic_loop.wav64"_asset, data->volume); break;
      case "TutorialScene"_scene: data->music = playSong("Audio/Songs/ingame_A_loop.wav64"_asset, data->volume); break;
      case "Scene"_scene:         playTrack(data, TRACK_INGAME_LOOP); break;
      case "EndScreen"_scene:
        if (User::gRunEndState.reason == User::EndReason::VICTORY)
          data->music = playSong("Audio/Songs/win_jingle.wav64"_asset, data->volume, false);
        else
          data->music = playSong("Audio/Songs/lose_jingle.wav64"_asset, data->volume, false);
        break;
      default: break;
    }
  }

  void destroy(Object& obj, Data *data)
  {
    stopMusic(data);
  }

  void update(Object& obj, Data *data, float deltaTime)
  {
    if (obj.getScene().getId() == "Scene"_scene) updateGameMusic(obj, data, deltaTime);
  }
}
