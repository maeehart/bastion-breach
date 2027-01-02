# Bastion Breach

**A 1–4 player couch co-op & casual phone 3D isometric tower defense** game built in freestanding C99 + SDL2 + OpenGL ES 3.0 on [`monokernel-iso`](https://github.com/maeehart/monokernel-iso).

Built to play **casually on an everyday Android phone** (tap-to-build right on 3D turret pads!) or **together on the couch with cheap hardware** — zero external assets, zero paywalls, pure arcade strategy.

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

- **Auto-Firing Pulse Carbine:** Your engineer fires tactical physical rounds to pop Energy Shields and pick off stragglers while you run between turret pads.
- **Overclock & Anti-Jam Aura (`+31%` Fire Rate):** Stand beside any friendly tower to boost its fire rate, **shield it from Disruptor jammer waves**, and instantly reboot jammed towers!
- **Stealth Scanner & Tactical EMP:** Heroes automatically reveal Cloaked Infiltrators within `5.5` tiles; trigger EMP (`Y` / `EMP`) to stun rushes, reveal cloaked units, and reboot all jammed towers nearby.
- **Truly Independent 1–4P Co-Op Build Selection:** Every player cycles their own tower blueprint independently — color-coded initial badges (`[M]`, `[O]`, `[P]`, `[L]`) track each builder on the bottom tower dock, corner cards show `< [TOWER $COST] >`, and floating world tooltips (`M:GAT $70` / `O:UPG $120`) show personal affordability right over your hovered pad!
- **Readable Economy & Resource Management:** Co-op splits starting budgets and kill bounties cleanly, selling refunds `65%`, **Next-Wave Intel** names both the enemy and its counter during prep, calling waves early pays a risk-scaled gold bonus, and **saving gold earns `+5%` interest** (up to `$25`/wave) on every wave clear. Outpost Alpha starts with a forgiving `20` Core HP; later arenas use `15`.
- **Direct-Start Android Phone Play:** Launches directly into a guided prep phase — tap any glowing turret pad to build, tap a built tower to upgrade or sell, tap ground to move, or use the gold-bordered `MENU` button (or Android Back) to restart or quit cleanly.

### Gentle Onboarding: One New Lesson at a Time
Outpost Alpha is the recommended starting arena. It provides `190` starting gold solo (scaled for co-op), `20` Core HP, smaller and slower early groups, and 10-second build breaks. **The first countdown waits until you build a tower**, so reading the intel never costs Core HP. Building your first tower starts the 12-second opening countdown; you can also tap/call the wave manually when ready. Every map's opening HP/count scaling is also softer than before. During prep, a two-line intel card names the incoming enemy and its counter; the first time an enemy appears on Outpost, a banner explains its vulnerability in context.

| Wave | New threat | What to learn and build |
|---|---|---|
| **1** | Swarmers only | Basic coverage: build a Gatling near the path and use hero fire |
| **2** | Runners + Stalkers | Speed and focus fire; no armor or shields yet |
| **3** | Armored Troopers | Physical resistance: switch to Tesla, Flamer, or Sniper |
| **4** | Energy Shielders + Phase Blinkers | Physical damage breaks shields; Cryo/EMP stops teleports |
| **5** | Splitter Broods + Cloaked Infiltrators | Cryo before splitting; hero scan/Cryo/Flamer reveals stealth |
| **6** | Disruptor Sappers + Bio-Healers | Snipe support units; Overclock or EMP counters jamming |
| **7** | Siege Brutes + combined arms | Flamer armor-melt and focus fire using earlier lessons |
| **8** | Hive Matriarch | Physical shield breaking, EMP for jam roars, and a coordinated defense |

| Waiting for your first tower | One-tap phone build |
|---|---|
| ![Build gate and counter intel](docs/bastion_onboarding.jpg) | ![Touch build releases the countdown](docs/bastion_touch_build.jpg) |

| First-spawn counter banner | Armored-wave intel |
|---|---|
| ![Swarmers counter banner](docs/bastion_counter_banner.jpg) | ![Armored counter intel](docs/bastion_armored_intel.jpg) |

### 6 Towers × 3 Upgrade Tiers (`MK1 → MK3`)
Every tower scales in range, damage, and fire rate across three tiers (with `MK3` towers gaining built-in **stealth detection**; selling refunds `65%` of invested gold):

| Key | Tower | Cost | Role | Best Used For |
|---|---|---|---|---|
| **1** | **Gatling Turret** (`GAT`) | `$70` | Rapid physical DPS | Stripping Energy Shields (`130%` dmg) & catching fast leaks |
| **2** | **Mortar Cannon** (`CAN`) | `$105` | Heavy physical AoE splash | Breaking clustered **Shielders** & **Splitter** swarms |
| **3** | **Cryo Emitter** (`CRY`) | `$90` | Area frost slow + scan | Locking **Phase Blinkers**, revealing **Cloaked**, shrinking **Splitters** (`3 → 2`) |
| **4** | **Tesla Coil** (`TES`) | `$130` | Armor-piercing chain lightning | Jumping 3–5 targets & shredding **Armored** columns (weak vs shields) |
| **5** | **Rail Sniper** (`SNP`) | `$145` | Long-range priority railgun | Auto-prioritizing **Bosses**, **Disruptors**, and **Bio-Healers** |
| **6** | **Plasma Flamer** (`FLM`) | `$100` | Burn DoT + `+25%` armor melt | Igniting **Splitters**, revealing **Cloaked**, melting Brutes & Bosses |

### 12 Enemy Archetypes & Tactical Counters
Battle through **48 campaign waves** (**8 waves per map**) plus aggressive **Endless Mode** (`1.28×` HP/wave) against **12 distinct alien archetypes**:

| Enemy | Tactical Threat | Counterplay |
|---|---|---|
| **Swarmer / Runner / Stalker** | Fast early swarms & ranged flankers | Gatling, Flamer, Cannon splash |
| **Armored Trooper** | Heavy plating (`55%` physical resist) | Tesla, Flamer burn (`+25%` dmg taken), Sniper |
| **Energy Shielder** | Regenerating cyan shield (`55%` energy resist!) | Physical fire (`130%` shield dmg): Gatling, Cannon, Hero carbine |
| **Phase Blinker** | Teleports `3` tiles forward when damaged | **Cryo slow** or **EMP stun** locks out blinking |
| **Splitter Brood** | Bursts into `3` Swarmers on death | Kill while **Cryo-chilled** (`2` Swarmers) + Flamer/Cannon AoE |
| **Cloaked Infiltrator** | Invisible to `MK1`/`MK2` towers | Hero scanner aura (`5.5` tiles), **Cryo**, **Flamer**, **EMP**, or **`MK3`** towers |
| **Disruptor Sapper** | Pulses `4`-tile jammer disabling towers for `2.6s` | Snipe early, stand beside tower (**Overclock anti-jam**), or **EMP** to reboot |
| **Bio-Healer** | Pulses `+16%` HP heal to nearby creeps | Rail Sniper priority targeting + Burst DPS |
| **Siege Brute** | Massive HP, `50%` slow resist, `4` Core dmg | Flamer armor-melt + MK3 Rail Snipers & Teslas |
| **Hive Matriarch Boss** | 2-phase Shielded Boss (`66%` Splitters + frenzy, `33%` Tower-Jamming Roar + Shield refresh, `8` Core dmg) | Coordinated Physical + Energy + Hero anti-jam & EMP |

### 6 Hand-Crafted Arenas + Endless Mode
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
| **Cycle Own Tower Blueprint** | `LB` / `RB` or `X` | `Q` / `E` or `1`–`6` | Tap bottom tower cards |
| **Sell Tower (`65%` refund)** | `B` | `X` / `Backspace` | Tap tower → `SELL` |
| **EMP / Call Wave Early** | `Y` | `Space` | Tap `EMP` / `WAVE +$X` pill |
| **Toggle `1×` / `2×` Speed** | `LT` / `RT` | `F` | Tap `1X/2X SPD` pill |
| **Pause / Menu / Drop-In** | `Start` / `Back` | `Esc` | Tap `MENU` or Android Back |
| **Exit Game** | Hold `Guide` 2s / `Back+Start` | `F10` | `MENU` → `QUIT GAME` |

*Title screen roster: **A** toggles IN/OUT, **Left/Right** picks name, **Up/Down** picks color, **LB/RB** picks map, **Start** launches. Profiles save to `~/.config/gamebox-controllers.json`.*

---

## Pause & Restart Safety

Bastion uses the shared [`mk_pause.h`](https://github.com/maeehart/monokernel-iso/blob/main/core/mk_pause.h) state machine on phone and TV. Pause entry ignores stray input for **0.35 s**. Restart Map, Restart Game, Next Map, and Quit Game require **two deliberate presses/taps**: the first arms the action, a 0.30 s bounce guard rejects accidental double presses, and the second press within 4 s executes it. Moving the cursor, Back, or tapping elsewhere disarms safely. TV keeps the separate 2 s Guide/Back+Start exit hold; Android adds a visible Quit Game button.

**Verified build:** Android `1.2.0` (`versionCode 5`), APK SHA-256 `681cb92425f17197b0fdf9ab00b55e4fc9ddaa2ec5c5b30c0b9e3e3ede43f1d1`; Linux SHA-256 `cb1262d278884567053368c4ab160804212f2ac215f79a6bd67de87eee5bf6f5`. Strict gameplay and touch tests, ASan/UBSan, and renderer scenes pass. Live phone checks cover the build gate, one-tap elevated-pad builds, counter intel, and early-wave play. Full evidence and limits: **[VERIFICATION.md](VERIFICATION.md)**. GameBox was updated atomically after idle confirmation; remote SHA-256 matches and `ldd` is clean. Launcher and wrapper were not changed.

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

Please read **[CONTRIBUTING.md](CONTRIBUTING.md)** for the fork/PR workflow, testing requirements, original-asset rules, and design guidelines.

**Contributions of all kinds are warmly welcomed — including AI-written code and PRs!**

- **AI-assisted & AI-written PRs are welcome:** Feel free to use AI coding assistants or agents to build new maps, towers, enemies, or quality-of-life improvements. Pull requests are **reviewed by both AI and Markus** together.
- **Open spirit:** The goal is not to protect assets or lock down the codebase — it's to create free/cheap fun for everybody! Take the code, remix it, add crazy tower synergies, or spin off a whole new tower defense game.
- **Great ways to jump in:**
  - New maps & multi-lane layouts in [`src/game.c`](src/game.c) (e.g., spiral fortresses, teleporter lanes, destructible bridges)
  - New towers (laser beam, drone hive, buff beacon, orbital strike!) or branching `MK3` specializations
  - Per-tower target-priority selectors (`First` / `Strongest` / `Closest` / `Shielded`) or difficulty presets (Casual / Hardcore)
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
- **[Beacon Buddies](https://github.com/maeehart/beacon-buddies)** — child-friendly 1–4P creature-friending harbor RPG with solo Android play
- **[monokernel-iso](https://github.com/maeehart/monokernel-iso)** — the shared zero-alloc C99 + GLES3 engine powering all four games

## License

[MIT License](LICENSE) — free to use, modify, share, and have fun with.
