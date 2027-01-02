# Contributing to Bastion Breach

Thanks for helping make Bastion Breach more welcoming, readable, and fun! Human and AI-assisted contributions are both welcome. AI tools may help draft code, tests, art, or documentation, but the contributor is responsible for reviewing the result and explaining the change.

## Ways to help

- Improve the Outpost Alpha teaching sequence and counter intel.
- Add towers, enemies, maps, difficulty options, accessibility settings, or touch improvements.
- Fix bugs, improve performance on phones/mini-PCs, or expand automated tests.
- Improve documentation, translations, screenshots, and onboarding.

Good first issues are usually small, focused changes with a regression test. New gameplay should preserve the principle that players can learn an enemy's vulnerability and understand how to counter it.

## Workflow

1. Fork the repository and create a focused branch.
2. Keep changes original and compatible with the MIT license. Do not submit copyrighted assets or secrets.
3. Build and test in a clean checkout:

   ```bash
   make -B all test
   make shots
   ```

4. Run ASan/UBSan for gameplay changes and check actual rendered frames. `err=0x0` alone does not prove that controls, animation, or HUD text are correct.
5. Update the README and verification notes when player-visible behavior changes.
6. Open a pull request describing the problem, the change, how you tested it, and any screenshots that help reviewers.

## Code and design guidelines

- Keep the game strict C99: `-std=c99 -Wall -Wextra -Werror -Wpedantic` must remain warning-free.
- Preserve 1–4 player independence, phone solo play, deterministic tests, and the shared anti-phantom pause contract.
- Do not deploy to a shared TV or interrupt an active family gaming session while testing.
- Keep early onboarding gradual. Avoid introducing several unrelated enemy mechanics in the same wave without explaining their counters.
- Keep late-wave action practical on budget Android devices and mini-PCs; do not claim unconditional frame rates.
- Build outputs, `android/local.properties`, private controller data, and machine-specific paths should not be committed.

By participating, you agree to thoughtful, respectful review and collaboration. Thank you!
