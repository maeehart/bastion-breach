# Bastion Breach — 3D Isometric Co-Op Tower Defense

A **1–4 player couch co-op & casual phone 3D isometric tower defense** game built in freestanding C99 on top of the shared [Monokernel Iso Engine](https://github.com/maeehart/monokernel-iso) with SDL2 + OpenGL ES 3.0+ — zero external assets, running at 100+ fps at 1080p on an Intel N100 mini-PC and smoothly on everyday Android phones.

> **Made for casual phone play & cheap hardware with family:** *Bastion Breach* is part of a four-game open-source collection meant to be played casually on a phone or on cheap hardware with the family — zero heavy downloads, zero paywalls, instant pick-up-and-play co-op. Licensed under the [MIT License](LICENSE): anybody can take these games, fork them, remix them, and create great fun with them!
>
> **Companion games on [`monokernel-iso`](https://github.com/maeehart/monokernel-iso):** [Maskward](https://github.com/maeehart/maskward) (3D tactical escape RPG) · [Astral Breach](https://github.com/maeehart/astral-breach) (1–4P co-op alien shooter) · [Snowball Showdown](https://github.com/maeehart/snowball-showdown) (1–4P family snowball arcade)

## Features

- **1–4 Player Couch Co-Op on TV / Mini-PC** (independent named controller roster, shared Reactor Core & wave director, shared bounty gold + last-hit bonuses, simultaneous building/upgrading/selling, mid-game drop-in).
- **Direct-Start Android Phone Play** (`dev.bastiontd.game`): tap-to-build directly on 3D turret pads, tap existing towers to upgrade/sell, tap the map to move your Combat Engineer, plus full Bluetooth/USB controller support.
- **Active Combat Engineers**: animated 3D heroes auto-fire pulse carbines at nearby hostiles, **overclock adjacent friendly towers (+31% fire rate)**, and unleash a **Tactical EMP Shockwave** on cooldown.
- **6 Distinct Towers × 3 Upgrade Tiers (`MK1 → MK3`)**:
  - **Gatling (`$60`)** — rapid twin-barrel kinetic DPS
  - **Cannon (`$95`)** — explosive AoE mortar artillery
  - **Cryo (`$80`)** — area frost slow emitter
  - **Tesla (`$115`)** — armor-piercing chain lightning spire (3–5 hops)
  - **Sniper (`$125`)** — long-range railgun boss killer
  - **Flamer (`$90`)** — burn DoT & lingering napalm ground pools
- **6 Hand-Crafted 38×24 Arenas** (`Outpost Alpha`, `Canyon Canal`, `Cryo Vault`, `Magma Foundry`, `Singularity Lab`, `Hive Citadel`) with 6 waves each (36 campaign waves + Endless Mode) and 7 alien archetypes including Healers, Armored Troopers, Brutes, and Hive Matriarch Bosses.

## Controls

| Action | Gamepad (TV / Co-Op) | Keyboard | Android Touch |
|---|---|---|---|
| Move Engineer / Pad Cursor | Left Stick / D-Pad | `WASD` / Arrows | Tap ground to move |
| Build / Upgrade Tower on Pad | `A` | `Space` / `Enter` | Tap empty pad (or selected tower) |
| Cycle Tower Blueprint | `LB` / `RB` | `Q` / `E` or `1`–`6` | Tap bottom tower cards |
| Sell Tower (70% refund) | `X` | `X` / `Backspace` | Tap tower → `SELL` |
| Trigger Tactical EMP Pulse | `B` / `RT` | `F` / `Shift` | Tap `EMP` button |
| Call Next Wave Early (+gold) | `Y` | `N` | Tap `NEXT` button |
| Pause / Drop-In Join | `Start` | `Esc` / `P` | Tap pause icon |
| Exit to Launcher | `Back + Start` or `Guide` | `F10` | Android Back |

## Build & Verify

### Linux / Mini-PC

Requires a C99 compiler (`gcc`/`clang`), `make`, SDL2, and OpenGL ES 3.0+ / EGL dev headers (Debian/Ubuntu: `libsdl2-dev libgles2-mesa-dev libegl1-mesa-dev`). Clone [`monokernel-iso`](https://github.com/maeehart/monokernel-iso) beside this repository:

```bash
git clone https://github.com/maeehart/monokernel-iso.git
git clone https://github.com/maeehart/bastion-breach.git
cd bastion-breach
make -B all test
./build/bastion_td --headless --shots build/shots --size 1280x720
./build/bastion_td --headless --bench --size 1920x1080
./build/bastion_td
```

### Android APK (`arm64-v8a`, API 26+)

Point `android/app/jni/SDL` to an SDL2 2.32.x source tree and run:

```bash
export ANDROID_SDK_ROOT=/path/to/android-sdk
export ANDROID_NDK_ROOT="$ANDROID_SDK_ROOT/ndk/<version>"
./android/build_apk.sh
adb install -r android/app/build/outputs/apk/debug/app-debug.apk
```
