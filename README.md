# AutoDriveView

Switch to first person when you enter a vehicle and back to third person when you leave. Look into turns with the left stick or A/D. Press **Page Down** to hide the HUD for a recording and press it again to bring it back.

[**Download v1.3.0 for Windows x64**](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.3.0/AutoDriveView-1.3.0-windows-x64.zip) · [Installation](#install-or-update) · [All releases](https://github.com/fjtb1989/AutoDriveView/releases)

## Controls and requirements

One ZIP includes all three controls. Target setup: **Tequila 0.8.1 in Native mode**, **VISE 1.1.0**, **game build 1.0.2.1** on Windows x64.

| Key | Action | Startup | Provided by |
| --- | --- | --- | --- |
| **Page Up** | Auto View on vehicle entry and exit | On | AutoDriveView.asi via VISE |
| **End** | Steer Look in first-person vehicle view | Off | AutoDriveView.asi via VISE |
| **Page Down** | Hide or restore the game HUD | HUD visible | Tequila's built-in trainer via the bundled [trainer.ini](trainer.ini) |

The HUD binding works independently of the camera plugin. It requires Tequila's built-in trainer to be unlocked. It needs neither VISE nor the F1 menu. Keep **F10** for Tequila settings and **F7** for manual camera changes.

## Install or update

1. Close the game. Extract the ZIP to a temporary folder.
2. With VISE installed, copy `plugins/AutoDriveView.asi` into Tequila's `plugins` folder. Replace the old ASI and keep one copy.
3. Find the folder containing your active `settings.ini`, usually `Tequila/data/7952987A/`. If you use a custom data directory, use that profile instead.
   - **No trainer.ini yet?** Copy `data/7952987A/trainer.ini` from the ZIP into that folder.
   - **Already have trainer.ini?** Back it up and keep your existing keys. Add or update the `hide_hud` line under `[keys]`. Create the section only if missing. Check for another action using PageDown first.
4. Launch in **Native** mode. Wait for your character to load. With menus closed, press **Page Down** once to hide the HUD and again to restore it.

```ini
[keys]
hide_hud = PageDown
```

**Recording tip:** The game may hide the map or pause interface along with the HUD. Return to gameplay and press Page Down to restore it. Separate overlays can stay visible. Close the VISE menu before using Page Down because it also uses that key for navigation.

Press the keys without modifiers while the game has focus. The camera switches show a two-second English notice at the lower right. Tequila handles Page Down directly, so it has no AutoDriveView notice.

## Downloads

| Version | Windows x64 | What's included | Verify |
| --- | --- | --- | --- |
| [v1.3.0](https://github.com/fjtb1989/AutoDriveView/releases/tag/v1.3.0) | [Download v1.3.0](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.3.0/AutoDriveView-1.3.0-windows-x64.zip) | Auto View, Steer Look and Hide HUD · baseline x64 | [SHA-256](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.3.0/SHA256SUMS.txt) |
| [v1.2.0](https://github.com/fjtb1989/AutoDriveView/releases/tag/v1.2.0) | [Download v1.2.0](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.2.0/AutoDriveView-1.2.0-windows-x64.zip) | Auto View and optional Steer Look | [SHA-256](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.2.0/SHA256SUMS.txt) |
| [v1.1.0](https://github.com/fjtb1989/AutoDriveView/releases/tag/v1.1.0) | [Download v1.1.0](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.1.0/AutoDriveView-1.1.0-windows-x64.zip) | Auto View only | [SHA-256](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.1.0/SHA256SUMS.txt) |

Choose the Windows ZIP for the compiled plugin. GitHub source archives contain the code and configuration only.

## Camera behavior

### Auto View

Entering a vehicle, including a motorcycle or passenger seat, selects first person. Getting out returns you to third person. A manual change lasts until you enter or leave a vehicle or turn Auto View back on.

### Steer Look

In a vehicle, select first person and press **End**. Steer with the left stick or A/D. The view eases into the turn and returns toward center when you release the input. The right stick takes priority for manual viewing. Aiming, looking behind and cinematic cameras suspend tracking.

The plugin reads the first XInput controller (slot 0) and falls back to the game steering axis if it is unavailable. It uses an 18% dead zone and a target of up to 15° to either side. It sends horizontal look input to the game, so the exact motion depends on the game camera and sensitivity settings. It leaves pitch, FOV and Tequila's auto-center preference alone.

## Troubleshooting

- Tequila Classic, VODKA and LMB are unsupported. Forcing `LARP_FIRST_PERSON` disables the plugin.
- Look for `AutoDriveView: Tequila Native ready 1.3.0` in `vise.log`. VISE loads the plugin independently of the launcher's DLL list.
- If steering has no effect, check for **Steer Look: ON** in first-person vehicle view. The log records the input source and whether the game accepted the look request. Try disabling other camera mods while testing.
- To uninstall or roll back, close the game. Remove or replace `plugins/AutoDriveView.asi` and restore your previous `hide_hud` binding or remove the added line. Keep other trainer settings.

## Build and test

Use Zig 0.14.1 and the VISE 1.1.0 developer SDK on Windows x64. Set `VISE_INCLUDE` to the folder containing `vise.h`, then run these commands in PowerShell.

```powershell
zig cc -target x86_64-windows-gnu -mcpu=baseline -std=c11 -Wall -Wextra -Werror "-I$env:VISE_INCLUDE" -Os -shared -s AutoDriveView.c -luser32 -lxinput9_1_0 -o AutoDriveView.dll
Copy-Item AutoDriveView.dll AutoDriveView.asi
zig cc -target x86_64-windows-gnu -mcpu=baseline -std=c11 -Wall -Wextra -Werror "-I$env:VISE_INCLUDE" -O1 -UNDEBUG test.c -luser32 -o test.exe
.\test.exe
```

The offline tests simulate VISE and XInput, use an isolated settings file and check vehicle transitions, steering, reversal, centering, manual override and hotkeys. Live logs from the release candidate on Tequila Native 0.8.1 confirmed both view transitions, Xbox input and camera movement. Other controller models have not been verified.

The Page Down binding was checked against Tequila 0.8.1 source and simulated offline. Its in-game behavior, including map visibility, still needs verification. The ASI test checks that Page Down is left to Tequila. When packaging, place `trainer.ini` in `data/7952987A/` and the ASI in `plugins/`. Include `INSTALL.txt` and `VISE-LICENSE.txt` in the ZIP root.

[VISE SDK license](VISE-LICENSE.txt)
