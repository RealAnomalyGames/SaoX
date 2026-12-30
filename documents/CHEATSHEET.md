# Sao-1X Lua Cheatsheet

This document lists the Sao-1X Lua API, including implemented functions and planned functions.

**Status key**
- **Implemented** — Present in the current runtime source.
- **Planned** — Documented for future implementation.

## Game Configuration

| Lua Syntax | Description | Parameters | Status |
|---|---|---|---|
| `game.width(1280)` | Sets the game window width in pixels. | Width: integer | Implemented |
| `game.height(720)` | Sets the game window height in pixels. | Height: integer | Implemented |
| `game.framerate(60)` | Sets the target game framerate. | Framerate: integer | Implemented |
| `game.on_start(function() ... end)` | Registers a callback that runs when the game starts. | Callback function | Implemented |
| `game.wait(60)` | Pauses the current script or callback for a specified number of frames. | Frames: integer | Implemented |
| `game.end()` | Ends the running game. | None | Implemented |

## Object Types and Images

| Lua Syntax | Description | Parameters | Status |
|---|---|---|---|
| `object.create_type("Player")` | Registers a new object type. | Object type name | Implemented |
| `object.set_image("Player", "assets/player.png")` | Assigns an image to an object type. | Object type name, image path | Implemented |
| `object.spawn("Enemy", 300, 200)` | Creates an instance of an object type in the active scene. | Object type name, X position, Y position | Implemented |
| `object.destroy("Enemy")` OR `object.destroy(self)` | Destroys all instances of a specified type, or the referenced object instance. | Object type name OR object reference | Implemented |

## Object Movement and Positioning

The object type form affects all active instances of that type. The `self` form targets the current object instance.

| Lua Syntax | Description | Parameters | Status |
|---|---|---|---|
| `object.move("Player", 90, 5)` OR `object.move(self, 90, 5)` | Moves an object horizontally and vertically. | Object type or reference, horizontal movement, vertical movement | Implemented |
| `object.move_horizontal("Player", 5)` OR `object.move_horizontal(self, 5)` | Moves an object horizontally. | Object type or reference, movement amount | Implemented |
| `object.move_vertical("Player", 5)` OR `object.move_vertical(self, 5)` | Moves an object vertically. | Object type or reference, movement amount | Implemented |
| `object.reverse_horizontal("Player")` OR `object.reverse_horizontal(self)` | Reverses an object's horizontal movement direction. | Object type or reference | Implemented |
| `object.reverse_vertical("Player")` OR `object.reverse_vertical(self)` | Reverses an object's vertical movement direction. | Object type or reference | Implemented |
| `object.set_position("Player", 640, 360)` OR `object.set_position(self, 640, 360)` | Sets an object's position. | Object type or reference, X position, Y position | Implemented |
| `object.set_random_position("Enemy")` OR `object.set_random_position(self)` | Places an object at a random position within the game window. | Object type or reference | Implemented |

## Object Callbacks

All callbacks use argument-free function declarations. Sao-1X provides the relevant object context through `self` and, for collisions, `other`.

| Lua Syntax | Description | Parameters | Status |
|---|---|---|---|
| `object.on_create("Player", function() ... end)` | Runs when an instance of the specified object type is created. | Object type name, callback function | Implemented |
| `object.on_destroy("Enemy", function() ... end)` | Runs when an instance of the specified object type is destroyed. | Object type name, callback function | Implemented |
| `object.on_update("Player", function() ... end)` | Runs during updates for instances of the specified object type. | Object type name, callback function | Implemented |
| `object.on_collision("Player", "Enemy", function() ... end)` | Runs when instances of the specified object types collide. `self` identifies the current object and `other` identifies the object it collided with. | First object type, second object type, callback function | Implemented |
| `object.on_mouse_click("Player", "left", function() ... end)` | Runs when the specified mouse button is clicked while over an instance of the object type. | Object type name, mouse button, callback function | Implemented |
| `object.on_key_held("Player", "W", function() ... end)` | Runs while the specified keyboard key is held for an instance of the object type. | Object type name, key, callback function | Implemented |

## Scenes

NOTE: If you experience an instant window close on your game, it means you do not have an active scene. Games MUST have an active scene.

| Lua Syntax | Description | Parameters | Status |
|---|---|---|---|
| `scene.create("MainMenu")` | Registers a new scene. | Scene name | Implemented |
| `scene.set_background("Level1", "assets/background.png")` | Assigns a background image to a scene. | Scene name, image path | Implemented |
| `scene.on_enter("Level1", function() ... end)` | Registers a callback that runs when the specified scene is entered. | Scene name, callback function | Implemented |
| `scene.change("Level1")` | Switches to the specified scene and clears objects from the previous scene. | Scene name | Implemented |

## Score and High Scores

| Lua Syntax | Description | Parameters | Status |
|---|---|---|---|
| `score.set(1000)` | Sets the current game score. | Score: number | Implemented |
| `score.add(10)` | Adds points to the current game score. | Points: number | Implemented |
| `highscore.show()` | Displays the high score. | None | Implemented |

## Audio

| Lua Syntax | Description | Parameters | Status |
|---|---|---|---|
| `audio.play("assets/explosion.wav")` | Plays an audio file. | Audio file path | Implemented |

## Messages

| Lua Syntax | Description | Parameters | Status |
|---|---|---|---|
| `message.show("Welcome to the game!")` | Displays a message to the player. | Message text | Implemented |

## Object Reference Notes

- `self` refers to the object instance currently being operated on.
- `other` refers to the other object involved in a collision.
- Object type names, such as `"Player"` and `"Enemy"`, target instances by type.
- Object references target individual instances.
- Sao-1X does not require users to create or manage unique object IDs.

## Image Formats

- PNG
- GIF

## Audio Formats

- WAV
- MP3
- OGG
