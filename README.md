# AutoDriveView

First person in a vehicle, third person on foot. **Page Up** toggles the automation without changing your current view when you turn it off.

**Windows x64** · **Tequila 0.8.1 Native** · **VISE 1.1.0** · **v1.1.0**

[**Download for Windows x64**](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.1.0/AutoDriveView-1.1.0-windows-x64.zip)  ·  [SHA-256](https://github.com/fjtb1989/AutoDriveView/releases/download/v1.1.0/SHA256SUMS.txt)  ·  [Release notes](https://github.com/fjtb1989/AutoDriveView/releases/tag/v1.1.0)

## Install

1. Install VISE 1.1.0 for Tequila Native and close the game.
2. Download **AutoDriveView-1.1.0-windows-x64.zip** from Releases. The automatic source archives are for developers.
3. Copy the included `plugins` folder into the Tequila launcher folder. When upgrading, replace only `AutoDriveView.asi`.
4. Start the game in **Native** mode. Once the player is available, the camera syncs after about a second.

```text
Tequila/
├── native/
│   └── tequila.exe
└── plugins/
    └── AutoDriveView.asi
```

## Controls

| Action | Result |
| --- | --- |
| Enter a vehicle | Switch to first person, including passenger seats and motorcycles. |
| Leave a vehicle | Return to third person. |
| Press **PgUp** | Toggle automation. A green **Auto View: ON** or orange **Auto View: OFF** appears at the bottom right for two seconds. |
| Press **F7** | Change the view manually. It stays that way until the next entry, exit or reactivation. |

Automation starts **ON** each session. While it is off, the plugin stops checking vehicle state. Turn it back on to sync with your current situation.

## Compatibility and troubleshooting

- Requires Tequila Native's F7 camera toggle and its `[picture] first_person` setting. Classic mode, VODKA and LMB are unsupported. If `LARP_FIRST_PERSON` forces a camera mode, AutoDriveView stays idle.
- Look for `loaded plugin 'AutoDriveView.asi'` and `AutoDriveView: Tequila Native ready` in `vise.log`. VISE loads the plugin independently of the launcher's DLL list.
- Keep the game in focus and press PgUp without modifiers. If the VISE HUD is unavailable, the log still records ON/OFF events.
- To uninstall, close the game and remove only `plugins/AutoDriveView.asi`. Use F7 to switch back if Tequila saved your last camera preference.

## How it works

The plugin queries VISE for the local player's vehicle state at most ten times a second. It waits for a stable transition and sends Tequila's F7 command to the focused game window only when the saved view differs. It doesn't write to save files, patch game memory or start a background service.

## Build and test

Use Zig 0.14.1 and the VISE 1.1.0 developer SDK on Windows x64. Set `VISE_INCLUDE` to the folder containing `vise.h`, then run these commands in PowerShell.

```powershell
zig cc -std=c11 -Wall -Wextra -Werror "-I$env:VISE_INCLUDE" -Os -shared -s AutoDriveView.c -luser32 -o AutoDriveView.dll
Copy-Item AutoDriveView.dll AutoDriveView.asi
zig cc -std=c11 -Wall -Wextra -Werror "-I$env:VISE_INCLUDE" -O1 -UNDEBUG test.c -luser32 -o test.exe
.\test.exe
```

The offline test uses a local test window, simulated VISE callbacks and a separate test settings file. It covers vehicle transitions, manual overrides, key holds, focus changes, HUD position and fade timing. Live logs on Tequila 0.8.1 Native confirmed both camera transitions and PgUp toggles. The HUD layout was tested offline and still needs in-game visual verification.

[VISE SDK license](VISE-LICENSE.txt)
