# Exporting Games with Sao-1X

Sao-1X includes a command-line exporter that packages a project into a standalone Windows game.

## 1. Supported Export Target

Sao-1X 1.0.0 supports:

**Windows 64-bit Modern**
- Windows 10 (64-bit)
- Windows 11 (64-bit)

Other export targets are not supported in this release.

## 2. Prepare Your Project

Your project should contain a `main.lua` file.

Example:

```text
MyGame/
├── main.lua
└── assets/
    ├── player.png
    ├── enemy.gif
    ├── background.png
    └── music.ogg
```

The `assets/` directory is optional. If present, its contents are copied into the exported game.

## 3. Export

Open PowerShell or Command Prompt in your project directory.

Run:

```powershell
C:\Path\To\Sao-1X\sao1x.exe export . --name MyGame
```

You can also specify the project directory:

```powershell
C:\Path\To\Sao-1X\sao1x.exe export MyGame --name MyGame
```

## 4. Export Options

| Option | Description |
|---|---|
| `--target` | Select the export target |
| `--name` | Set the exported game name |
| `--output` | Set a custom output directory |

The default target is `windows-64-bit-modern`.

Example:

```powershell
sao1x.exe export MyGame --target windows-64-bit-modern --name MyGame
```

Set a custom output directory:

```powershell
sao1x.exe export MyGame --output releases/MyGame
```

## 5. Output

By default, the exported game is placed in:

```text
MyGame/
└── build/
    └── Windows-64-bit-Modern/
        └── MyGame/
```

The output contains the game executable, `main.lua`, project assets, and required runtime DLLs.

The exact dependency files depend on the Sao-1X release package.

## 6. Distribute Your Game

After exporting, test the game from its output directory.

You can distribute the complete output directory by:

- Creating a ZIP archive.
- Uploading it to a game storefront.
- Providing it through your own website.
- Packaging it in an installer.

Do not distribute only the executable. The runtime DLLs, script, and assets are needed.

Players do not need the Sao-1X development framework installed separately.

## 7. Important Script Disclosure

In version 1.0.0, exported games include their `main.lua` script.

This means players can inspect or modify the Lua script and potentially alter the behavior of the game.

Do not include secrets, credentials, private keys, or sensitive information in your scripts.

A future release may introduce a compiler-based export process.

## 8. Commercial Distribution

You may distribute games made with Sao-1X under the applicable license.

- Personal and noncommercial games may use the free license.
- Commercial games require the $99 Sao-1X Commercial License.

The Commercial License covers unlimited commercial projects, including client work. It does not require per-game payments or royalties.

Read `COMMERCIAL-LICENSE.md` before commercial distribution.

**Neptune-Sao Corporation™**
