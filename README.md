# retronomicon-platformer

2D platformer rules for the Retronomicon engine. The module needs no window, sound or
graphics driver. It is built as part of the
[workspace](https://github.com/rithgroove/retronomicon-workspace), not alone.

| Header in `retronomicon/platformer/` | Contents |
| --- | --- |
| `tile_grid.h` | Solid, one-way and hazard tiles |
| `body.h` | Position, size and velocity of something that moves |
| `collision.h` | `moveBody()`, which moves a body and reports floors, ceilings and walls |
| `movement_settings.h` | Every number that decides how movement feels |
| `player_controller.h` | Running, jumping and dropping through platforms, one fixed step at a time |
| `controls.h` | The keys and buttons of the moves, which the player can change and save |
| `level.h`, `level_loader.h` | A level and its JSON reader. The header lists the map symbols. |
| `platformer_world.h` | A whole level in play: coins, spikes, checkpoints, enemies and the exit |

A scene that draws it comes next. The
[platformer plan](https://github.com/rithgroove/retronomicon-workspace/wiki/Platformer-Plan)
explains the design.

## Test

From the workspace root:

```sh
cmake -S . -B build-native
cmake --build build-native --target retronomicon-platformer-tests
```

The build runs the tests.
