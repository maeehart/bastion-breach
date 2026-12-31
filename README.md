# Bastion Breach — 3D Isometric Co-Op Tower Defense

Built on the shared C99 **Monokernel Iso Engine** (`../iso-engine`, `4077af9`) with SDL2 + OpenGL ES 3.0+.

## Features

- **1–4 Player Couch Co-Op on GameBox TV** (independent named controller roster, shared Reactor Core & wave director, shared bounty gold + last-hit bonuses, simultaneous building/upgrading/selling, mid-game drop-in).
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

## Build & Verify

```bash
make -B all test
./build/bastion_td --headless --shots build/shots --size 1280x720
./build/bastion_td --headless --bench --size 1920x1080
android/build_apk.sh
```
