# Sao-1X

**Sao-1X** is a code-only 2D game development framework developed by
**Neptune-Sao Corporation™**.

Build 2D games using Lua scripting and export them as standalone Windows
applications.

## Features

- Code-only 2D game development.
- Embedded Lua 5.4 scripting.
- SDL3-based rendering and input.
- Object creation, movement, and destruction.
- Scene management.
- Collision detection.
- Keyboard and mouse input.
- Animated GIF and PNG image support.
- WAV, MP3, and OGG audio support.
- Score and local high-score systems.
- In-game messages.
- Frame-based script waiting.
- Standalone Windows game exporting.

## System Requirements

### Development

- Windows 10 or Windows 11.
- 64-bit Windows system.
- Sao-1X v1.0.0.

### Exported Games

Players need a compatible 64-bit Windows 10 or Windows 11 system.

The exported game includes the required Sao-1X runtime dependencies.
Players do not need to install Sao-1X separately.

## Getting Started

1. Download Sao-1X from the official release page.
2. Extract the downloaded package.
3. Create a folder for your game.
4. Create a `main.lua` file inside that folder.
5. Add your game's assets in an `assets` directory.
6. Run your game using Sao-1X.

See [GETTING-STARTED.md](GETTING-STARTED.md) for a walkthrough.

## Running a Game

From a terminal in your project directory:

```powershell
sao1x.exe main.lua
