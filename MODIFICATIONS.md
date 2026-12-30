# KR-106 V2: what was modified

KR-106 V2 is a **modified version** of [Ultramaster KR-106](https://github.com/kayrockscreenprinting/ultramaster_kr106)
v2.5.13 (commit `bc15caee`, 7 May 2026) by Karl LaRocca and contributors.
Modified by Nosfeicon on 28 to 30 December 2026. It is not an official Ultramaster release.
Please do not report KR-106 V2 problems to the original project; report them at
<https://github.com/AlienateHuman/KR-106-V2/issues>.
Tested only on Windows 11 (64-bit), as a VST3 in REAPER.

Like the original, it is licensed under the [GNU GPL v3](LICENSE), without any warranty.

## Changed

- **Panels:** two photo-realistic panels, 1982 (wood sides) and 1984 (grey), which follow the 1982/1984 switch.
  Sharp from 100 to 300 %.
- **Controls:** new sliders, buttons, switches, knobs, lights and keys. Menus, preset list, tooltip and dialogs use one palette.
- **Sliders:** clicking the slot moves the handle there. The 4-step HPF goes to the nearest step.
- **Window size:** limited to the screen when it opens and in the settings menu, including the host's Windows scaling.
  The preferred size stays saved.
- **POWER off:** the mouse wheel over the hidden sound name does nothing.
- **Panel font:** the subset file used to draw the lettering is renamed "Pane Sans" (reserved font name).
- **Sound banks:** a bank loaded from another folder is copied to the KR-106 V2 folder first. That file is never written to.
- **Reopening a project with the switch on 60:** VCF FREQ and HPF come back as saved. The original converts them once more
  each time a project is opened (`setStateInformation` and `getStateInformation` in `Source/PluginProcessor.cpp`).
- **Installs next to the original:** its own name, plugin codes and data folder (`KR106-V2`).
- **About screen, file properties and documentation:** say that this version is modified, and from what.
- **Tools:** `tools/verif-habillage`, `tools/mesure-affichage`, `tools/rendre-son` and `tools/essai-etat` (tests, off by default).

## Not changed

- **The sound engine** (`Source/DSP`), the factory sounds and the parameters. 297 of 298 offline
  renders, including the 256 sounds of the default bank, matched the original bit for bit on Windows x64. The other one is
  the reopened project with the switch on 60, changed on purpose by the fix above.

To see every change, compare this source code with that commit of the original.
