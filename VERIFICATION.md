# Bastion Breach v1.2.0 — verification record

## Final artifacts

- Android package: `dev.bastiontd.game`
- Android version: `1.2.0` (`versionCode 5`), `arm64-v8a`, minSdk 26, targetSdk 34
- APK SHA-256: `681cb92425f17197b0fdf9ab00b55e4fc9ddaa2ec5c5b30c0b9e3e3ede43f1d1`
- Installed `base.apk` SHA-256: identical to the APK above
- Linux `build/bastion_td` SHA-256: `cb1262d278884567053368c4ab160804212f2ac215f79a6bd67de87eee5bf6f5`

## Onboarding changes verified

- Outpost Alpha starts with `190` gold solo, `20` Core HP, and a first-wave build gate. The first countdown waits indefinitely until a tower exists; reading never costs Core HP.
- Wave 1 contains six Swarmers only, with gentle HP and slow spawning. Wave 2 introduces Runners/Stalkers. Armor waits until wave 3, followed by shields/blinks, broods/stealth, support units, combined arms, and the boss.
- Later-map opening HP and counts are also reduced. Co-op HP/count scaling is less aggressive than before.
- Every wave has separate enemy and counter text. Every enemy archetype has a first-spawn vulnerability banner on Outpost Alpha.
- The README tower table now matches the actual `1–6` selection order.

## Automated checks

Passed from the Debian jail:

- Strict C99 gameplay suite with `-Wall -Wextra -Werror -Wpedantic`.
- Strict C99 touch suite covering elevated screen-space pad picking, fat-finger tolerance, exact build cost, and tutorial-gate release.
- ASan/UBSan runs of both suites, including leak detection.
- A simple-defense simulation: two ordinary Gatlings clear all six tutorial Swarmers with at most two Core damage.
- A no-tower simulation proves the first wave never auto-starts while the player is reading; building the first tower starts the countdown.
- Six map scenes on generic, Mali, Intel, and AMD renderer paths during v1.2.0 verification, plus a final generic run after the touch fix; all reported `err=0x0`.

## Live Moto G Power checks

Verified on serial `ZL83284JKJ` with the final APK:

- After 15 seconds without building, the screen still showed `BUILD A TOWER TO START`, `CORE 20/20`, and zero hostiles.
- The same pad tap that previously only moved the Engineer now built a Gatling: gold changed `$190 → $120`, upgrade/sell controls appeared, and the opening countdown started.
- A second tower was built and the first two waves cleared with `20/20` Core HP.
- Wave 3 displayed `WEAK TO ENERGY: TESLA / FLAMER / SNIPER`. The unchanged Gatling-only defense then struggled against armor, demonstrating why the counter lesson matters rather than making every enemy trivially weak.
- First-spawn banners were visually checked for Swarmers and the opening counter flow.
- Final installed APK hash matched byte-for-byte; version is `1.2.0 (5)`.

Review images are in `docs/`; additional local evidence is under `build/android/` (ignored by Git).

## Deployment and limits

- **GameBox is updated.** After the user confirmed nobody was playing, an 8-hour-old stale Bastion process was stopped. The verified binary was uploaded, checked with a second idle test and remote `ldd`, backed up, and atomically renamed to `/opt/gamebox/games/bastion_td/bastion_td`. Local and remote SHA-256 both equal `cb1262d278884567053368c4ab160804212f2ac215f79a6bd67de87eee5bf6f5`; no libraries are missing. Launcher, wrapper, and catalog were not changed, and no game was launched or benchmarked merely for deployment.
- The new touch path is verified by automation and real Android taps. No new physical multi-controller TV session was performed.
- Renderer checks are functional checks, not an unconditional frame-rate guarantee.
- Later waves remain challenging by design. The opening teaches counters instead of removing every resistance or support mechanic.
