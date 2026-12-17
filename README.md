# RobloxStretch

Stretched look and saturation control for Roblox on Windows, **without changing your screen resolution**.

It copies the screen on your graphics card, stretches the middle part to fullscreen and shows it in a click-through window. It does not inject into Roblox or edit its files.

## Features

- Width slider, or type your own width and height
- Saturation slider
- White dot pointer that matches the stretched picture

## How to use

1. Open Roblox and join a game.
2. Start `RobloxStretch.exe`.
3. Set your sliders, then press **F7** to hide them.

| Key | Action |
|-----|--------|
| F6 | White dot on/off |
| F7 | Show/hide sliders |
| F8 | Quit |

## Requirements

- Windows 10 (version 2004 or newer) or Windows 11
- Roblox on your main monitor

## Good to know

- The left and right edges of the game get cut off.
- It adds a little delay.
- Anything on top of Roblox shows up in the stretched picture.
- This is an early version with little testing.
- Not made or approved by Roblox. Use it at your own risk.

## Build it yourself

With MinGW-w64:

```
g++ -O2 -static -mwindows RobloxStretch.cpp -o RobloxStretch.exe -ld3d11 -ldxgi -ld3dcompiler -lcomctl32 -luuid
```
