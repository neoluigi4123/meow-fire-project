# Meow Fire

*Kitty Cat Taken Away by the Fireman to Put Out Fire*

Our entry for the [N64DevJam 2026](https://64.moria.wtf/jam/2026/) (theme: **Fire**).

A cat gets recruited (kidnaped) by the firemens to put out fires.

## Running it

Download the ROM from our [itch.io page](https://neoluigiyt.itch.io/kitty-cat-taken-away-by-the-fireman-to-put-out-fire) *(or in releases if you dare)* and load it on a flashcart (SummerCart64, EverDrive...) or an accurate emulator like [ares](https://ares-emu.net/).

| | |
|---|---|
| Real hardware | Yes |
| NTSC | Yes |
| PAL | Yes |
| Expansion Pak | Not required |
| Rumble Pak | Not used |

> [!WARNING]
> Old emulators (Project64, Mupen64Plus...) are not supported. They don't emulate the hardware accurately enough for libdragon games. Use ares or real hardware.

## Controls

| Button | Action |
|---|---|
| Control Stick | Move |
| B | Attack |
| A | Zoomies (when the gauge is full) |

## Credits

**The Hachimi Fire Moew Team :3**

| | |
|---|---|
| **Neo** | Lead dev, tech lead, polish, art, 3D modeling, enemy AI, music, SFX, UI/UX |
| **Thecoolsun** | Procedural generation, combat system, UI/UX |
| **Poutrashkov** | Gameplay / 3C, enemy AI, UI/UX, the staff roll |

**Playtesters:** Poiboy, Neo's sister, Bauko., Bocboc8, Alouki, Krystal, Harturionmensque, Theproule, Octa, RoyalCheddar Prime

**Special thanks:** Nico Sinban, Poiboy (for setting up a server so playtesters could play without any setup), and the N64Brew community

The game is made with [Pyrite64](https://github.com/HailToDodongo/pyrite64), on top of [libdragon](https://github.com/DragonMinded/libdragon) and [Tiny3D](https://github.com/HailToDodongo/tiny3d).

## AI disclosure

We're entering the **Classic Jam**. Everything in the game was made by hand: code, art, 3D models, music, sound effects and text.

We occasionally used AI chat as a research tool, the same way you'd use a search engine or a forum, mostly early for the devs on to understand how libdragon and Pyrite64 work (for example the `[[P64::Name("Player")]]` attributes, or how `data->` is shared between scripts). Nothing it produced was copied into the game. Most of our documentation came from Pyrite64's own docs and example scripts.

## License

Copyright (C) 2026–2027 The Hachimi Fire Moew Team. All rights reserved, except as stated below.

This repo is public so you can see how the game was made: the code, the history, and the decisions behind them.

**You can:**
- Read and study everything here.
- Copy or adapt pieces of the **code** (a system, a function, a technique) into your **own, different** projects, commercial or not. Credit is not required.

**You can't:**
- Redistribute the game or its ROM, original or modified.
- Fork it to continue, remake, port, or release a version of Meow Fire.
- Use the name, characters, story, art, 3D models, or music.

Meow Fire stays ours, and we may keep developing it in the future. If you want to do something not covered here, ask us.

The N64DevJam organisers have permission to host and distribute the ROM as part of the jam.

> [!NOTE]
> Third-party libraries (libdragon, Tiny3D, Pyrite64) keep their own licenses. See their repo above.
