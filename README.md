# Sao-1X

**A code-only 2D game development framework.**

Sao-1X is a 2D game development framework by **Neptune-Sao Corporation™**. It gives developers a straightforward Lua scripting API for creating games, managing scenes and objects, handling input, playing audio, and exporting standalone Windows games.

**Version:** 1.0.0  
**Initial platform:** Windows 10 and Windows 11 (64-bit)  
**Export target:** Windows 64-bit Modern

## Features

- Code-only game development using Lua 5.4.
- Native SDL3-powered game window and rendering.
- 2D object creation, movement, positioning, and collision detection.
- Scene creation, backgrounds, and scene transitions.
- Keyboard and mouse input.
- Object and scene lifecycle callbacks.
- Frame-based waiting and game control.
- Score tracking and local high-score leaderboard.
- Audio playback.
- PNG images and animated GIFs.
- WAV, MP3, and OGG audio support.
- Command-line game execution.
- Standalone Windows game exporting.

## Download

Download Sao-1X from its official itch.io release page:

**[Sao-1X on itch.io](ITCH_IO_PAGE_URL)**

The framework is free for personal and noncommercial use. Commercial use requires a one-time **$99 Commercial License**, available separately on itch.io.

## Getting Started

1. Download and extract the Sao-1X release.
2. Create a folder for your game.
3. Place your `main.lua` script in that folder.
4. Add your game assets in an optional `assets/` directory.
5. Open PowerShell or Command Prompt in your project directory.
6. Run your game:

```powershell
path\to\sao1x.exe main.lua
```

For a detailed walkthrough, see [GETTING-STARTED.md](GETTING-STARTED.md).

## Project Structure

A typical Sao-1X project looks like this:

```text
MyGame/
├── main.lua
└── assets/
    ├── player.png
    ├── background.png
    ├── enemy.gif
    └── music.ogg
```

`main.lua` is the game's entry script. Assets can be organized into subdirectories inside `assets/`.

## Running Games

Run a script directly:

```powershell
sao1x.exe main.lua
```

Or use the explicit run command:

```powershell
sao1x.exe run main.lua
```

If no script is specified, Sao-1X looks for `main.lua` in the current working directory.

## Exporting Games

Sao-1X includes a command-line exporter for creating standalone Windows games.

```powershell
sao1x.exe export MyGame --name MyGame
```

The exporter packages the game player, Lua script, assets, and required runtime dependencies into an output directory.

Players do not need to install the Sao-1X development framework separately.

See [EXPORTING-GAMES.md](EXPORTING-GAMES.md).

**Important:** Version 1.0.0 packages the Lua script with the exported game. The script is not compiled or protected from inspection or modification. Do not put passwords, private keys, or other secrets in game scripts.

## Documentation

| Document | Description |
|---|---|
| `GETTING-STARTED.md` | Creating and running your first game |
| `CHEATSHEET.md` | Sao-1X scripting API reference |
| `EXPORTING-GAMES.md` | Exporting and distributing games |
| `TROUBLESHOOTING.md` | Common issues and solutions |
| `LICENSE.md` | Personal and noncommercial license |
| `COMMERCIAL-LICENSE.md` | Commercial-use license terms |
| `COMMERCIAL-LICENSE-PROOF.md` | Proof of commercial license ownership |
| `THIRD-PARTY-NOTICES.md` | Third-party software acknowledgements |

## Licensing

Sao-1X is proprietary software owned by **Neptune-Sao Corporation™**.

- Personal use: Free.
- Noncommercial use: Free.
- Commercial use: Requires a one-time $99 Commercial License.

The commercial license allows unlimited commercial projects, including games developed for clients. It is perpetual and does not require renewals or activation.

Purchasing the license does not transfer ownership of Sao-1X or grant permission to redistribute the framework itself.

Read `LICENSE.md` and `COMMERCIAL-LICENSE.md` before use.

## Support

For release downloads, announcements, and commercial licensing, visit the official Sao-1X itch.io page.

## Copyright

Copyright © 2026 Neptune-Sao Corporation™. All rights reserved.

Sao-1X is a trademark/product of Neptune-Sao Corporation™.
