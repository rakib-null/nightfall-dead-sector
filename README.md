
# NIGHTFALL: DEAD SECTOR — 3D Horror Zombie FPP Shooter (C++ / OpenGL / FreeGLUT)

A complete, self-contained 3D First-Person Perspective (FPP) Horror Zombie Shooting Game built with **C++11**, **OpenGL (Fixed-Function Pipeline)**, **GLU**, and **FreeGLUT**. Zero external asset files are required out of the box — all textures and PCM `.wav` horror audio are synthesized procedurally in memory at startup.

## Playing in Code::Blocks (Recommended)
1. Double-click **`NightfallDeadSector.cbp`** (or open it via **File → Open...** in Code::Blocks).
2. Select **Release** (clean full-window mode) or **Debug** in the build target dropdown.
3. Press **`F9`** (**Build and Run**). All FreeGLUT, OpenGL, GLU, and WinMM static linker flags are preconfigured inside the `.cbp` file.

---

## Project Structure

| File | Responsibility |
| :--- | :--- |
| `main.cpp` | FPP camera, 60 FPS game loop, `keys[256]` input, mouse-look warping, combat, 3-chance system, and 2D `gluOrtho2D` HUD |
| `audio.h` | Procedural 16-bit PCM `.wav` synthesizer (pistol, AR, minigun, sniper, RPG launch, explosion, zombie growl, player hurt, looping horror drone) via `PlaySoundA` + `mciSendStringA` (`-lwinmm`) |
| `textures.h` | 128×128 procedural mipmapped OpenGL textures (cracked stone floor, horror concrete wall, decayed blood-stained zombie skin, brushed gunmetal, rusted crate) with `#ifdef USE_STB_IMAGE` PNG override hook |
| `levels.h` | Five horror arenas with distinct `glFog` mood, lighting (including asylum flicker and blood moon), 3D props, and AABB collision |
| `weapons.h` | Five multi-part hierarchical 3D weapon viewmodels with metallic specular shading, recoil, walk bob, 6-barrel spinning minigun, muzzle flash, RPG-7 rocket projectile, flame trail, and expanding 3D explosion |
| `zombies.h` | Hierarchical animated 3D zombies with glowing emissive red eyes, `atan2` tracking, Ray-Sphere hitscan (2× headshot multiplier), and Sphere-Sphere RPG splash damage |

---

## Five Levels & Weapons

1. **Level 1 (Easy) — Midnight Courtyard | Tactical Pistol**: Cold blue-grey fog, gravestones & pillars, semi-auto pistol, `10%` zombie hit damage.
2. **Level 2 (Intermediate) — Infected Asylum | Assault Rifle**: Sickly green fog, flickering overhead light, asylum columns, rapid-fire AR, `15%` zombie hit damage.
3. **Level 3 (Hard) — Rusted Warehouse | Heavy Minigun**: Amber industrial fog, warehouse crates, 6-barrel spinning minigun, `20%` zombie hit damage.
4. **Level 4 (Professional) — Blood Moon Ruins | Sniper Rifle**: Deep crimson fog, ruined towers & blood moon, Right-Click zooms `gluPerspective` FOV `60° → 15°` with 2D sniper scope overlay, `25%` zombie hit damage.
5. **Level 5 (Extreme) — Containment Bunker | RPG-7 Launcher**: Hellish dark red/ash fog, hazard blast walls, physical 3D rocket projectile + expanding AoE explosion, `30%` zombie hit damage.

---

## Controls

- **`W / A / S / D`**: Move
- **`Mouse`**: Look / Aim (cursor locked to center)
- **`Left Click` (hold for AR/Minigun)**: Fire Weapon
- **`Right Click` (Level 4)**: Toggle Sniper Scope Zoom (`60° ↔ 15°`)
- **`F`**: Toggle 3D Flashlight Spotlight (`GL_LIGHT1`)
- **`1 – 5`**: Instant Level Switch (Debug / Demo)
- **`R`**: Restart Game from Level 1
- **`ESC`**: Quit

---

## How to Compile & Run

### Windows (PowerShell / MinGW-W64)
Run the included build script:
```powershell
.\build.ps1
.\horror_fps.exe
```

Or compile directly with `g++`:
```powershell
$env:PATH = "C:\Program Files\CodeBlocks\MinGW\bin;$env:PATH"
g++ -std=c++11 -O2 -Wall -Wextra -DFREEGLUT_STATIC main.cpp -o horror_fps.exe -lfreeglut_static -lopengl32 -lglu32 -lwinmm -lgdi32 -static-libgcc -static-libstdc++
```

### Linux (Ubuntu / Debian / Arch)
Install FreeGLUT (`sudo apt install freeglut3-dev`), then run:
```bash
g++ -std=c++11 -O2 -Wall -Wextra main.cpp -o horror_fps -lglut -lGL -lGLU -lm
./horror_fps
```

---

## Swapping in Custom Assets (Optional)
- **Custom `.wav` audio**: Place files in `assets/audio/` (`pistol.wav`, `rifle.wav`, `minigun.wav`, `sniper.wav`, `rpg.wav`, `explosion.wav`, `zombie_hit.wav`, `player_hurt.wav`, `ambient_drone.wav`). Any missing file falls back to the built-in synthesizer.
- **Custom `.png` textures**: Place `stb_image.h` in this folder, add PNGs in `assets/textures/` (`floor.png`, `wall.png`, `zombie.png`, `gunmetal.png`, `crate.png`), and compile with `-DUSE_STB_IMAGE`.
#
