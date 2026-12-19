# Controls

The start menu offers **Play**, **Keys and shortcuts**, **View tutorial**, and **Quit**. Select with the mouse or press `1`, `2`, `3`, or `4`. During play, `F1` opens the searchable key reference and `Esc` returns to the menu. The tutorial uses `Enter` for the next step and `Backspace` for the previous step.

## Cube and solver

| Input | Action |
| --- | --- |
| `Q`, `W`, `E`, `R`, `T`, `Y` | Clockwise R, L, U, D, F, B face turns |
| Drag a sticker | Turn the selected layer in the drag direction |
| `X` | Generate a scramble |
| `Z` or `C` | Solve a 2x2 or 3x3 cube |
| `S` | Compute a plan, then perform one solution move per press |
| `Ctrl+Z`, `Ctrl+Y`, `Ctrl+Shift+Z` | Undo and redo |
| `F3` | Cycle 3x3, 4x4, 5x5, 2x2 |
| `+`, `-` | Increase or decrease turn speed |
| Notation field | Enter a sequence such as `R U R' U2`; on 4x4/5x5, use layer prefixes such as `2R` or `3U'` |

The notation field validates the whole sequence before it queues any move. Inputs during a running turn are queued. The 4x4 and 5x5 sizes support free play; their Solve and Step controls are disabled because those sizes have no solver.

## Camera and animation

| Input | Action |
| --- | --- |
| Drag the background | Orbit the camera |
| Mouse wheel / up and down arrows | Zoom or move the camera closer/farther |
| Left and right arrows | Orbit horizontally |
| `Shift` plus left or right arrow | Pan horizontally |
| `4`, `5`, `6`, `7` | Front, isometric, top, and back view presets |
| `F` | Toggle automatic orbit |
| `Home` or **Fit view** | Reframe the cube or active animation without changing cube state |
| `1`, `2`, `3` during 3x3 play | Toggle snake, breathing, expansion |
| `M`, `N` | Expand or contract the cube |
| `Space` | Change the gap between pieces; resets the cube |

The **Animations** panel shows which choreography is running. Animation controls are disabled for 2x2, 4x4, and 5x5. The framing camera is temporary; moving or zooming manually returns control to the user.

## Lighting, appearance, and utility

| Input | Action |
| --- | --- |
| `Tab` | Select one of the two lights |
| `K` | Toggle the selected light |
| `L` | Cycle fixed, flashlight, orbit, and manual light modes |
| `V` | Cycle light colors |
| `A`/`D`, `U`/`J`, `O`/`P` | Move the selected light on X, Y, and Z |
| `B`, `H`, `G`, `I` | Toggle shadows, beveled edges, attenuation, and HDR |
| `8`, `9`, `0` | Cycle the cube skin, sky, and bloom |
| `F2` | Hide or show panels |
| `F12` | Save a screenshot to `captures/` next to the executable |

The Lighting and View panels expose the corresponding controls with labels. Settings are saved to `settings.ini` next to the executable when the application exits.
