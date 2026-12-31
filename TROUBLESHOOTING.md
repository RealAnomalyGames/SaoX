# Sao-1X Troubleshooting

This document covers common problems when installing, running, and exporting games with Sao-1X.

## Sao-1X Does Not Start

Check that:

- You extracted the complete release package.
- You are using Windows 10 or Windows 11, 64-bit.
- The framework executable and its required DLL files are together.
- Your antivirus or security software has not quarantined a required file.

If the problem continues, download a fresh copy of the release.

## Lua Script Not Found

Sao-1X looks for `main.lua` in the current working directory when no script path is provided.

Make sure:

- Your project contains `main.lua`.
- You opened PowerShell or Command Prompt in the project directory.
- The script path is correct.

You can provide the full script path:

```powershell
sao1x.exe "C:\Games\MyGame\main.lua"
```

## Images Are Not Loading

Check that:

- The image file exists.
- The path is spelled correctly.
- The file uses PNG or GIF.
- The relative path is correct for the current working directory.

For example:

```lua
object.set_image("Player", "assets/player.png")
```

## Audio Is Not Playing

Check that:

- The audio file exists.
- The path is correct.
- The file uses WAV, MP3, or OGG.
- Your system has an available audio playback device.

Audio playback may be unavailable if the audio subsystem cannot initialize.

## Objects Are Not Appearing

Check that:

- The object type was created with `object.create_type`.
- An active scene exists.
- You called `scene.change` to activate a scene.
- The object was spawned with `object.spawn`.

For example:

```lua
scene.create("Main")
scene.change("Main")

object.create_type("Player")
object.spawn("Player", 400, 300)
```

## Export Fails

Check that:

- The project directory exists.
- The project contains `main.lua`.
- The output directory is writable.
- You are using the supported `windows-64-bit-modern` target.
- The Sao-1X release package contains the required game player and runtime dependencies.

Try exporting to a different output directory.

## Exported Game Does Not Start

Make sure you distributed the entire exported folder, not just the executable.

The folder must retain its game script, assets, and runtime DLLs.

## Game Assets Work in Development but Not After Export

Use relative paths that match your project structure.

For example:

```lua
audio.play("assets/music.ogg")
```

The exported game runs from its own directory, so its assets should remain inside the exported `assets/` directory.

## Still Having Problems?

Check `GETTING-STARTED.md`, `CHEATSHEET.md`, and `EXPORTING-GAMES.md`.

For additional assistance, visit the official Sao-1X itch.io page.

**Neptune-Sao Corporation™**
