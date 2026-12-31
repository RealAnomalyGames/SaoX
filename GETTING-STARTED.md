# Getting Started with Sao-1X

Welcome to Sao-1X 1.0.0!

This guide walks you through creating and running your first Sao-1X game.

## 1. Requirements

- Windows 10 or Windows 11, 64-bit.
- Sao-1X 1.0.0.
- A text editor for writing Lua scripts.

You do not need to install Lua separately. Lua 5.4 is included in the Sao-1X runtime package.

## 2. Create a Project

Create a folder for your game:

```text
MyFirstGame/
```

Inside it, create a file named:

```text
main.lua
```

Your project can also contain an `assets/` directory:

```text
MyFirstGame/
├── main.lua
└── assets/
    ├── player.png
    └── background.png
```

## 3. Your First Game

Put this code in `main.lua`:

```lua
game.width(800)
game.height(600)
game.framerate(60)

scene.create("Main")
scene.change("Main")

object.create_type("Player")
object.set_image("Player", "assets/player.png")

object.spawn("Player", 400, 300)

object.on_key_held("Player", "W", function()
    object.move_vertical("Player", -5)
end)

object.on_key_held("Player", "S", function()
    object.move_vertical("Player", 5)
end)

object.on_key_held("Player", "A", function()
    object.move_horizontal("Player", -5)
end)

object.on_key_held("Player", "D", function()
    object.move_horizontal("Player", 5)
end)
```

This creates a window, activates a scene, creates a Player object, and allows movement using WASD.

If you do not have a player image yet, remove the `object.set_image` line and create the object without an image.

## 4. Run Your Game

Open PowerShell or Command Prompt in your project directory.

Run:

```powershell
C:\Path\To\Sao-1X\sao1x.exe main.lua
```

Alternatively:

```powershell
C:\Path\To\Sao-1X\sao1x.exe run main.lua
```

Replace the path with the location where you extracted Sao-1X.

You can also run `sao1x.exe` without a script argument if your current working directory contains `main.lua`.

## 5. Add Assets

Place images and audio in your `assets/` directory.

Supported image formats:

- PNG
- GIF, including animation

Supported audio formats:

- WAV
- MP3
- OGG

Example:

```lua
audio.play("assets/music.ogg")
```

Asset paths are relative to the process's current working directory. Run the framework from your project directory so those paths resolve as expected.

## 6. Learn the API

Open `CHEATSHEET.md` for the scripting API and examples.

It covers:

- Game configuration.
- Scenes.
- Objects.
- Movement and positioning.
- Collision detection.
- Keyboard and mouse input.
- Score and high scores.
- Audio and messages.
- Game control and frame waiting.

## 7. Export Your Game

When your game is ready, you can export it as a standalone Windows game:

```powershell
C:\Path\To\Sao-1X\sao1x.exe export . --name MyFirstGame
```

See `EXPORTING-GAMES.md` for details.

## Next Steps

Experiment with scenes, object types, movement, collisions, audio, and score tracking.

Have fun making games with Sao-1X!

**Neptune-Sao Corporation™**
