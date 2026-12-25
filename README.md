# HD Trigger Finder

A Geometry Dash editor utility for **Geometry Dash 2.2091**, **Geode 6.1.0**, and **Android ARM64**.

When a level is opened in the editor, the mod scans its objects and selects supported triggers whose direct target group contains at least one object and every object in that group is marked High Detail.

## Detection rules

- Move (901)
- Alpha (1007)
- Toggle (1049)
- Rotate (1346)
- Animate (1585)
- Touch (1595)
- Pulse (1006), only when Pulse Target Type is explicitly `Group` (value `1`); Channel pulses are ignored.

The target group is read from trigger property key `51`. Object group membership is read from key `57`, High Detail from key `103`, and Pulse Target Type from key `52`.

The scan is deliberately conservative:

- A target group must be a positive group ID.
- At least one object must belong to the target group.
- Every object in that group must have High Detail enabled.
- It does not infer channel targets, indirect effects, or group chains.
- Shake triggers are not scanned.
- Matches are selected in one batch, preserving the editor's existing selection.

## Build

The included GitHub Actions workflow builds the **Android64** `.geode` package against Geode SDK 6.1.0. Push this project to a GitHub repository and run the workflow from the Actions tab (or push to `main`). Download the workflow artifact and install the `.geode` file in Geode.

For a local build, install the Geode CLI, Android NDK, and Android64 Geode binaries, then run:

```sh
geode build -p android64
```

The resulting package is in `build-android64/`.

## Implementation note

Object properties are read from `GameObject::getSaveString()` using the documented level-object key/value serialization. This avoids depending on guessed internal member names for trigger target settings.
