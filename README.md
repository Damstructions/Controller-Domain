VIBECODED MOD!

This mod was generated with Claude Opus 5.5.

The reason why this mod exists was because I had enough screwing around with this game on the Steam Deck to use the freaking controller, so I asked Claude to force the game to show and use controller inputs only, as I do not understand this area and just wanted to play the goddamn game.

Be advised that this mod will immediately disable keyboard inputs for Binary Domain, excluding AltF4 and the like. You can look under ## Settings if this is an issue.

# Binary Domain – PadOnly (force Xbox controller input)

A drop-in `dinput8.dll` proxy for the Steam PC version of Binary Domain (32-bit `BinaryDomain.exe`).
While it's installed the game only receives Xbox controller (XInput) input; keyboard and mouse are ignored,
so on-screen prompts and controls stop flipping to mouse/keyboard.

## How it works
`BinaryDomain.exe` reads keyboard + mouse through DirectInput 8 (`DINPUT8.dll`) and the pad through
XInput 1.3. Windows loads `dinput8.dll` from the game folder first, so this DLL sits in between:
- Keyboard and mouse DirectInput devices still get created (so the game doesn't error), but their
  state always reads as "nothing pressed, no movement".
- The game's `PeekMessageA` loop never sees mouse/keyboard window messages (Alt+Tab / Alt+F4 / Alt+Enter still work).
- `GetCursorPos` returns a fixed position, so a bumped mouse can't wake up mouse mode.
- XInput is untouched, so the controller and rumble work normally.
- **Xbox 360 button icons:** the launcher bakes keyboard-key pictures into `savedata\IconCFG.txt`
  (`icons="0"`), and the game pastes those over its own Xbox 360 button art. The mod makes the game
  skip that file, so it falls back to its built-in Xbox 360 prompts. Your IconCFG.txt is not changed.
  The patch checks the exe first; if it doesn't match the Steam build it is skipped and noted in
  `BinaryDomainPadOnly.log`.

## Install
1. Copy `dinput8.dll` and `BinaryDomainPadOnly.ini` into
   `...\steamapps\common\Binary Domain\` (next to `BinaryDomain.exe`).
2. In the launcher (`BinaryDomainConfiguration.exe`) select the Xbox 360 controller option.
3. Play. A `BinaryDomainPadOnly.log` appears next to the exe showing what the mod did. Press **Ctrl+F12** in-game to toggle the mod on/off (you'll hear a beep).

## Uninstall
Delete `dinput8.dll`, `BinaryDomainPadOnly.ini` and `BinaryDomainPadOnly.log` from the game folder.

## Settings (`BinaryDomainPadOnly.ini`)
| Key | Default | Meaning |
|---|---|---|
| BlockKeyboard | 1 | Mute keyboard |
| BlockMouse | 1 | Mute mouse |
| FilterWindowMessages | 1 | Drop mouse/keyboard window messages |
| FreezeCursor | 1 | Freeze the cursor position the game reads |
| ForceXboxIcons | 1 | Use the game's built-in Xbox 360 button icons |
| ToggleKeyWithCtrl | 123 (F12) | Ctrl+key toggles the mod; 0 disables the hotkey |

## Build from source
Linux/WSL: `apt install g++-mingw-w64-i686`, then `sh build.sh` → `dist/`.
Visual Studio: create a Win32 (x86) DLL project with `src/padonly.cpp` + `src/dinput8.def`, link `dxguid.lib`.
