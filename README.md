# AutoDriveView

Switch to first person when you get in a vehicle and back to third person when you get out. Turn on **Steer Look** to look into a turn as you steer.

**Windows x64** · **Tequila Native 0.8.1** · **VISE 1.1.0** · **Game build 1.0.2.1**

## Downloads

| Version | Windows x64 | What's included | Verify |
| --- | --- | --- | --- |
| [v1.2.0](https://github.com/fjtb1989/AutoDriveView/releases/tag/v1.2.0) | [**Download v1.2.0**](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.2.0/AutoDriveView-1.2.0-windows-x64.zip) | Auto View and optional Steer Look | [SHA-256](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.2.0/SHA256SUMS.txt) |
| [v1.1.0](https://github.com/fjtb1989/AutoDriveView/releases/tag/v1.1.0) | [Download v1.1.0](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.1.0/AutoDriveView-1.1.0-windows-x64.zip) | Auto View only | [SHA-256](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.1.0/SHA256SUMS.txt) |

[All releases](https://github.com/fjtb1989/AutoDriveView/releases) · Choose a Windows ZIP above for the compiled plugin. GitHub's source archives are for developers.

## Install, update or roll back

1. Install VISE 1.1.0 for Tequila Native and close the game.
2. Copy the ZIP's `plugins` folder into your Tequila folder. To change versions, replace only `plugins/AutoDriveView.asi`. Keep a single copy.
3. Start in **Native** mode. Allow about a second for the initial view to sync once your character is available.

```text
Tequila/
├── native/
│   └── tequila.exe
└── plugins/
    └── AutoDriveView.asi
```

## Controls

| Key | Action | Startup |
| --- | --- | --- |
| **Page Up** | Toggle Auto View for vehicle entry and exit. Turning it off leaves the current view alone. | **ON** |
| **End** | Toggle Steer Look in first-person vehicle view. | **OFF** |
| **F7** | Switch the camera manually with Tequila. | Manual |

The two switches work independently. Press a key without modifiers while the game is focused and the menus are closed. A small English status message appears at the lower right for two seconds. Page Down is unassigned.

### Auto View

Entering a vehicle, including a motorcycle or passenger seat, selects first person. Getting out returns you to third person. A manual change lasts until you enter or leave a vehicle or turn Auto View back on.

### Steer Look

In a vehicle, select first person and press **End**. Steer with the left stick or A/D. The view eases into the turn and returns toward center when you release the input. The right stick takes priority for manual viewing. Aiming, looking behind and cinematic cameras suspend tracking.

The plugin reads the first XInput controller (slot 0) and falls back to the game steering axis if it is unavailable. It uses an 18% dead zone and a target of up to 15° to either side. It sends horizontal look input to the game, so the exact motion depends on the game camera and sensitivity settings. It leaves pitch, FOV and Tequila's auto-center preference alone.

## Troubleshooting

- Tequila Classic, VODKA and LMB are unsupported. Forcing `LARP_FIRST_PERSON` disables the plugin.
- Look for `AutoDriveView: Tequila Native ready 1.2.0` in `vise.log`. VISE loads the plugin independently of the launcher's DLL list.
- If steering has no effect, check for **Steer Look: ON** in first-person vehicle view. The log records the input source and whether the game accepted the look request. Try disabling other camera mods while testing.
- To uninstall, close the game and remove only `plugins/AutoDriveView.asi`. Use F7 to change the last camera preference saved by Tequila.

## Build and test

Use Zig 0.14.1 and the VISE 1.1.0 developer SDK on Windows x64. Set `VISE_INCLUDE` to the folder containing `vise.h`, then run these commands in PowerShell.

```powershell
zig cc -std=c11 -Wall -Wextra -Werror "-I$env:VISE_INCLUDE" -Os -shared -s AutoDriveView.c -luser32 -lxinput9_1_0 -o AutoDriveView.dll
Copy-Item AutoDriveView.dll AutoDriveView.asi
zig cc -std=c11 -Wall -Wextra -Werror "-I$env:VISE_INCLUDE" -O1 -UNDEBUG test.c -luser32 -o test.exe
.\test.exe
```

The offline tests simulate VISE and XInput, use an isolated settings file and check vehicle transitions, steering, reversal, centering, manual override and hotkeys. Live logs from the release candidate on Tequila Native 0.8.1 confirmed both view transitions, Xbox input and camera movement. Other controller models have not been verified.

[VISE SDK license](VISE-LICENSE.txt)
