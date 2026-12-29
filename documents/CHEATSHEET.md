# Sao-1X Lua Cheatsheet

| Lua Syntax | Description | Parameters |
|---|---|---|
| `game.width(800)` | Sets the game window width in pixels. | Width: integer (1–16384) |
| `game.height(600)` | Sets the game window height in pixels. | Height: integer (1–16384) |
| `game.framerate(60)` | Sets the target game framerate. | Framerate: integer (1–1000) |
| `object.create_type(""Player"")` | Registers a new object type. | Object type name: string |
| `"object.set_image(""Player"", ""assets/player.png"")"` | Assigns an image to an object type. | Object type name, image path |
| `"object.spawn(""Player"", 400, 300)"` | Creates an instance of an object type in the active scene. | Object type name, X position, Y position |
| `"object.on_create(""Player"", function() ... end)"` | Registers a callback that runs whenever an instance of the specified type is created. | Object type name, callback function |
| `"object.on_destroy(""Player"", function() ... end)"` | Registers a callback that runs when an instance is removed during a scene transition. | Object type name, callback function |
| `"scene.create(""Level1"")"` | Registers a new scene. | Scene name: string |
| `"scene.set_background(""Level1"", ""assets/background.png"")"` | Assigns a background image to a scene. | Scene name, image path |
| `"scene.on_enter(""Level1"", function() ... end)"` | Registers a callback that runs when the specified scene is entered. | Scene name, callback function |
| `"scene.change(""Level1"")"` | Switches to the specified scene and clears objects from the previous scene. | Scene name: string |
