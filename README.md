# Balrog

[![Platform](https://img.shields.io/badge/Platform-Windows-0078D4.svg)]()
[![Target](https://img.shields.io/badge/Target-AssaultCube-orange.svg)]()
[![Developed for](https://img.shields.io/badge/Developed%20for-Mithrandir-crimson.svg)](https://github.com/feniksds/Mithrandir)

Balrog is an input-injection cheat for **AssaultCube**, developed as an evaluation and verification tool for [Mithrandir](https://github.com/feniksds/Mithrandir), a research project focused on anti-cheat input validation. Testing Mithrandir required an input-injection cheat like a pixelbot, but none exist for AssaultCube. Because developing a pixelbot was not part of the project scope, the decision was made to emulate one instead.

To achieve this, an existing external memory cheat by [BobBuilder123](https://github.com/bobbuilder123/AssaultCubeExternalBobBuilder) was modified. Instead of writing to game memory, Balrog reads enemy locations to calculate 2D screen coordinates, generating the input to shoot targets. Because Windows games can receive mouse input as either **Legacy Input** (processed HID reports sent as standard window messages) or **Raw Input** (unmodified HID reports requiring application registration), Balrog implements two injection methods to evaluate [Mithrandir](https://github.com/feniksds/Mithrandir) across both models:
* **User Mode API (`SendInput`):** Generates legacy window messages directly via the Win32 `SendInput` function (without requiring HID reports) to evaluate Mithrandir's legacy input detection.
* **User Mode Driver ([FakerInput](https://github.com/Ryochan7/FakerInput)):** Acts as a virtual mouse dispatching HID reports to the RIT, generating raw input to evaluate Mithrandir's raw input detection.

## Features

Balrog adds the following features to the original external cheat by [BobBuilder123](https://github.com/bobbuilder123/AssaultCubeExternalBobBuilder):

* **Triggerbot:** Automatically fires when an enemy aligns with the crosshair. This feature is built to operate both in the original memory-based mode (modifying game memory) and in the pixelbot emulation mode (injecting synthetic mouse clicks).
* **Target Input Generation & Movement Smoothing:** Translates coordinates read from memory into 2D screen coordinates to generate aiming patterns toward targets. A custom strafing and movement smoothing algorithm simulates human-like mouse motion, dynamically adjusting the aim based on active player movement (configured around an AZERTY keyboard layout).
* **Legacy Input Injection (`SendInput`):** Implemented as described in the overview above.
* **Raw Input Injection ([FakerInput](https://github.com/Ryochan7/FakerInput)):** Follows the injection mechanism outlined earlier.

## License

This project is licensed under the [GNU General Public License v3.0](./LICENSE).
