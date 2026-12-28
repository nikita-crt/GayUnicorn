<div align="center">

<img width="325" height="541" alt="image" src="https://github.com/user-attachments/assets/38250eee-c89c-45de-967e-ad870cc5ca34" />


# Gay Unicorn

**Peggle** (PSP · PopCap · `NPEG00038`), on its way to running natively on PC.<br>
The game's MIPS code is translated to C++ ahead of time and compiled for your CPU. No emulator, no JIT.

![Status](https://img.shields.io/badge/status-playable%20first%20level-yellow)
![Platform](https://img.shields.io/badge/platform-Linux-informational)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![Vulkan](https://img.shields.io/badge/graphics-Vulkan-AC162C?logo=vulkan&logoColor=white)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![Crab Recomps](https://img.shields.io/badge/Crab%20Recomps-PSP-e8453c)](https://github.com/topics/crab-recomps)

</div>

## Status

First day (2026-12-20): it boots through the logos and the title screen, makes a profile (the game's own keyboard),
saves to the memory stick, and the first Adventure stage can be played: aim, shoot, pegs light up and the score counts.
Sound and the rest of the game are not checked yet.

<p align="center">
  <img src="docs/assets/screenshots/title.png" width="32%" alt="Title screen">
  <img src="docs/assets/screenshots/adventure.png" width="32%" alt="Adventure menu">
  <img src="docs/assets/screenshots/stage-one.png" width="32%" alt="Stage one, a shot on its way">
</p>

## How it works

```
your EBOOT ──► psp_recomp ──► C++ (one function per guest function) ──► compiler ──► PeggleNative
                                                                                        │
                                        PSP system calls (threads, files, GE, audio) ◄──┘
                                        answered by the HLE runtime in profiles/peggle/host
```

The PSP's Allegrex CPU code becomes ordinary C++. When the game calls the PSP operating system, the runtime answers
instead ("high-level emulation"): it reads the `.xpr` files from your extracted disc, plays sound through SAS and
ATRAC3+, and draws the GE command lists with Vulkan.

## Building from source

> Linux only for now. You need CMake 3.20+, Ninja, a C++20 compiler, Vulkan, SDL2 and `glslangValidator`.

### 1. Prepare your game files

The EBOOT on the disc is encrypted. [PPSSPP](https://www.ppsspp.org/download/) can save a decrypted copy: tick
**Settings > Tools > Developer tools > Dump decrypted EBOOT.BIN on game boot**, start the game, and it appears as
`NPEG00038_EBOOT.BIN` under `PSP/SYSTEM/DUMP`.

```
profiles/peggle/original/
├── NPEG00038_EBOOT.ELF      ← your decrypted EBOOT
└── PSP_GAME/                ← extracted from your UMD image
    └── USRDIR/ …
```

### 2. Build the translator and translate your EBOOT

```bash
cmake -S . -B out/unicorn -G Ninja -DCMAKE_BUILD_TYPE=Release -DPSPRECOMP_PROFILE=peggle -DPSPRECOMP_NATIVE_CPU=ON
cmake --build out/unicorn --target psp_recomp
./out/unicorn/psp_recomp profiles/peggle/original/NPEG00038_EBOOT.ELF \
    --auto profiles/peggle/generated 0x08804000 0x4000
cmake -S . -B out/unicorn
cmake --build out/unicorn --target PeggleNative
```

### 3. Run

```bash
./out/unicorn/profiles/peggle/PeggleNative \
    --eboot profiles/peggle/original/NPEG00038_EBOOT.ELF --game-dir profiles/peggle/original
```

Saves go to `~/.local/share/gayunicorn/memstick` (`PSPRECOMP_MEMORY_STICK=<folder>` to use another one).
F1 opens the settings menu.

## Roadmap

1. **Run it right**: boot to the menus, then the Adventure, music and sound.
2. **Launcher and museum**: pick your ISO, build, play, and browse the game's files.
3. **Make it nice**: high resolution, widescreen, 60 FPS, controller remapping.

## Crab Recomps

Gay Unicorn is part of **[Crab Recomps](https://github.com/topics/crab-recomps)**, a family of static PSP recompilations built on Ocean Crab's runtime:

- **[Ocean Crab](https://github.com/nikita-crt/OceanCrab)** — *SpongeBob's Truth or Square*
- **[Cyborg Kitty](https://github.com/nikita-crt/CyborgKitty)** — *Rengoku II: The Stairway to H.E.A.V.E.N.*
- **[Spooky Cerberus](https://github.com/nikita-crt/SpookyCerberus)** — *LEGO Harry Potter: Years 1-4*
- **Gay Unicorn** — *Peggle* (this repo)

## Credits

- **[Spooky Cerberus](https://github.com/nikita-crt/SpookyCerberus)**, **[Cyborg Kitty](https://github.com/nikita-crt/CyborgKitty)**
  and **[Ocean Crab](https://github.com/nikita-crt/OceanCrab) / PSPRecomp**: the translator and the runtime this
  project stands on.
- The renderer, SDL layer and SAS audio come, through Ocean Crab, from
  [elmasas/lcs-recomp](https://github.com/elmasas/lcs-recomp) (MIT).
- [PPSSPP](https://github.com/hrydgard/ppsspp): the reference for how the PSP's system calls behave (no code copied).

Peggle is © PopCap Games / Electronic Arts. This is a non-commercial fan preservation project, not affiliated with or
endorsed by them.
