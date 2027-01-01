# Bastion Breach

**A 1–4 player couch co-op & casual phone 3D isometric tower defense** game built in freestanding C99 + SDL2 + OpenGL ES 3.0 on [`monokernel-iso`](https://github.com/maeehart/monokernel-iso).

Built to play **casually on an everyday Android phone** (tap-to-build right on 3D turret pads!) or **together on the couch with cheap hardware** (100+ fps at 1080p on an Intel N100 mini-PC with up to four controllers) — zero external assets, zero paywalls, pure arcade strategy.

> **Open for everybody:** Licensed under the [MIT License](LICENSE). The goal is not to protect assets — it's to create free, cheap fun for everybody. Fork it, design new maps, invent new towers or bosses, and create great fun with it!

| Outpost Alpha: 4-Player Co-Op Defense | Cryo Vault: Dual-Portal X-Crossover |
|---|---|
| ![Bastion Breach Outpost Alpha](docs/bastion_outpost.png) | ![Bastion Breach Cryo Vault](docs/bastion_cryo.png) |

| Magma Foundry: Core Peninsula | Hive Citadel: Twin Portals & Matriarch Bosses |
|---|---|
| ![Bastion Breach Magma Foundry](docs/bastion_magma.png) | ![Bastion Breach Hive Citadel](docs/bastion_hive.png) |

---

## What You Play

### Active-Hero Co-Op Tower Defense
You don't just watch towers shoot from the sidelines — every player controls an animated **3D Combat Engineer** right on the battlefield:

- **Auto-Firing Pulse Carbine:** Your engineer automatically engages nearby hostiles while you run between turret pads.
- **Overclock Aura (`+31%` Fire Rate):** Stand near any friendly tower to supercharge its fire rate — coordinating who boosts the killbox makes a huge difference on tough waves!
- **Tactical EMP Shockwave:** Unleash an area-of-effect stun & shockwave pulse on cooldown to halt armored rushes right inside your artillery zone.
- **Simultaneous 1–4P Co-Op:** All players build, upgrade, sell, and trigger EMPs at the same time with shared reactor core health, shared wave bounties, last-hit gold bonuses, and drop-in co-op at any moment.
- **Direct-Start Android Phone Play:** Launches directly into the action — tap any glowing turret pad to build, tap a built tower to upgrade or sell, tap anywhere on the ground to send your engineer there, or connect any Bluetooth/USB gamepad.

### 6 Towers × 3 Upgrade Tiers (`MK1 → MK3`)
Every tower scales in range, damage, and fire rate across three visual tiers (and refunds 75% of invested gold if sold):

| Tower | Cost | Role | Best Used For |
|---|---|---|---|
| **Gatling Turret** (`GAT`) | `$60` | Rapid kinetic DPS | Cheap early defense & finishing fast runners |
| **Cryo Emitter** (`CRY`) | `$80` | Area frost slow | Grouping packs inside Cannon & Flamer killzones |
| **Plasma Flamer** (`FLM`) | `$90` | Burn DoT + napalm ground pools | Melting tightly packed swarms on tight corners |
| **Mortar Cannon** (`CAN`) | `$95` | Heavy explosive AoE splash | Clearing clustered waves & armored formations |
| **Tesla Coil** (`TES`) | `$115` | Armor-piercing chain lightning | Jumping across 3–5 targets & cracking armored troops |
| **Rail Sniper** (`SNP`) | `$125` | Long-range high-impact railgun | Picking off Healers, Brutes & Hive Matriarch bosses |

### 6 Hand-Crafted Arenas + Endless Mode
Battle through **36 campaign waves** (6 waves per map) and keep pushing into **Endless Mode** against **7 alien archetypes** — Swarmers, Runners, Spitters, Healers, Armored Troopers, Heavy Brutes, and giant Hive Matriarch Bosses:

| # | Arena | Theme & Layout |
|---|---|---|
| 1 | **Outpost Alpha** | Starport hangar & coolant channels — classic S-curve killbox |
| 2 | **Canyon Canal** | Hydro-plant twin crossings — dual bridges over water |
| 3 | **Cryo Vault** | Sub-zero nitrogen chasm — dual-portal X-crossover |
| 4 | **Magma Foundry** | Molten smelter bridges — 270-degree core peninsula |
| 5 | **Singularity Lab** | Quantum 3-tier citadel — twin lanes circling the Archon spire |
| 6 | **Hive Citadel** | Crimson alien breach — twin hive portals & multi-boss finale |

---

## Controls

| Action | Gamepad (1–4P Co-Op) | Keyboard | Android Touch |
|---|---|---|---|
| **Move Engineer / Select Pad** | Left Stick / D-Pad | `WASD` / Arrows | Tap ground to move |
| **Build / Upgrade Tower** | `A` | `Enter` / `Space` | Tap empty pad or built tower |
| **Cycle Tower Blueprint** | `LB` / `RB` or `X` | `Q` / `E` or `1`–`6` | Tap bottom tower cards |
| **Sell Tower (75% refund)** | `B` | `X` / `Backspace` | Tap tower → `SELL` |
| **Tactical EMP Pulse** | `Y` | `Space` | Tap `EMP` button |
| **Toggle `1×` / `2×` Speed** | `LT` / `RT` | `F` | Tap speed button |
| **Pause / Drop-In Join** | `Start` / `Back` | `Esc` | Tap pause icon |
| **Exit to Launcher** | `Back + Start` or `Guide` | `F10` | Android Back |

*Title screen roster: **A** toggles IN/OUT, **Left/Right** picks name, **Up/Down** picks color, **Start** launches. Profiles save to `~/.config/gamebox-controllers.json`.*

---

## Build & Run

### Linux / Mini-PC
Requires a C99 compiler (`gcc`/`clang`), `make`, SDL2, and OpenGL ES 3.0+ / EGL dev headers (`libsdl2-dev libgles2-mesa-dev libegl1-mesa-dev` on Debian/Ubuntu). Clone [`monokernel-iso`](https://github.com/maeehart/monokernel-iso) beside this repo:

```bash
git clone https://github.com/maeehart/monokernel-iso.git
git clone https://github.com/maeehart/bastion-breach.git
cd bastion-breach

make -B all test
./build/bastion_td
```

Headless rendering & performance benchmark:

```bash
./build/bastion_td --headless --shots build/shots --size 1280x720
./build/bastion_td --headless --bench --size 1920x1080
```

### Android APK (`arm64-v8a`, API 26+)
Point `android/app/jni/SDL` to an SDL2 2.32.x source tree and run:

```bash
export ANDROID_SDK_ROOT=/path/to/android-sdk
export ANDROID_NDK_ROOT="$ANDROID_SDK_ROOT/ndk/<version>"
./android/build_apk.sh
adb install -r android/app/build/outputs/apk/debug/app-debug.apk
```

---

## Contributing (Humans & AI Welcome!)

**Contributions of all kinds are warmly welcomed — including AI-written code and PRs!**

- **AI-assisted & AI-written PRs are welcome:** Feel free to use AI coding assistants or agents to build new maps, towers, enemies, or quality-of-life improvements. Pull requests are **reviewed by both AI and Markus** together.
- **Open spirit:** The goal is not to protect assets or lock down the codebase — it's to create free/cheap fun for everybody! Take the code, remix it, add crazy tower synergies, or spin off a whole new tower defense game.
- **Great ways to jump in:**
  - New maps & multi-lane layouts in [`src/game.c`](src/game.c) (e.g., spiral fortresses, teleporter lanes, destructible bridges)
  - New towers (laser beam, drone hive, buff beacon, orbital strike!) or branching `MK3` specializations
  - New enemy abilities (shielded carriers, splitting swarmers, tower-disruptors) or boss mechanics
  - Tower target-priority selector (`First` / `Strongest` / `Closest`), call-next-wave-early bonuses, or wave preview banners
  - New procedural sound effects in [`src/audio.c`](src/audio.c) or ports to cheap handhelds/Raspberry Pi
- **Before opening a PR:**
  1. Run `make -B all test` — keep strict C99 (`-std=c99 -Wall -Wextra -Werror -Wpedantic`) warning-free and all tests passing.
  2. Keep 4-player late-wave action fast on budget mini-PCs and Android phones.
  3. Describe what changed and how it plays (screenshots from `--headless --shots` are always appreciated!).

---

## Companion Games on `monokernel-iso`

- **[Maskward](https://github.com/maeehart/maskward)** — branching-narrative 3D tactical escape RPG
- **[Astral Breach](https://github.com/maeehart/astral-breach)** — 1–4P couch co-op & phone 3D twin-stick alien shooter
- **[Snowball Showdown](https://github.com/maeehart/snowball-showdown)** — 1–4P family couch co-op & phone 3D snowball fight
- **[monokernel-iso](https://github.com/maeehart/monokernel-iso)** — the shared zero-alloc C99 + GLES3 engine powering all four games

## License

[MIT License](LICENSE) — free to use, modify, share, and have fun with.
