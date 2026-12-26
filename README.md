# High Detail and Empty Trigger Finder

A vibecoded Geometry Dash editor utility for **Geometry Dash 2.2091**, **Geode 6.1.0**, and **Android ARM64**, to help with optimizing levels.

The mod adds two manual actions to the editor pause menu:

- **HD Triggers** selects supported triggers where every object in their direct target group is marked High Detail, so that you can mark the triggers as High Detail too, or delete them entirely if making a ULDM copy or something.
- **Empty Triggers** selects supported triggers whose target group have no objects assigned, so that they can be deleted. Target group `0` is also treated as empty.

Scans are run when the corresponding pause-menu button is pressed.

## Supported triggers

- Move (901)
- Pulse (1006), only when Pulse Target Type is `Group`. Channel-targeted Pulse triggers are ignored.
- Alpha (1007)
- Toggle (1049)
- Rotate (1346)
- Follow (1347), either the Target Group ID or Follow Group ID are sufficient
- Animate (1585)
- Touch (1595)
- Stop (1616)
- On Death (1812)
- Follow Player Y (1814)
- Reset (3618)
  
## Object properties

The mod reads serialized object properties using `GameObject::getSaveString()`:

- Object ID: key `1`
- Target Group ID: key `51`
- Pulse Target Type: key `52`
- Group membership: key `57`
- Follow Group ID: key `71`
- High Detail: key `103`

## Build

The included GitHub Actions workflow builds the **Android64** `.geode` package against Geode SDK 6.1.0. Push this project to GitHub and run the workflow from the Actions tab (or push to `main`). Download the workflow artifact and install the `.geode` file in Geode.

For a local build, install the Geode CLI, Android NDK, and Android64 Geode binaries, then run:

```sh
geode build -p android64
```

The resulting package is in `build-android64/`.
