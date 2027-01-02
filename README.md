# Lyaten's Utils

A vibecoded collection of editor utilities, gameplay fixes, and quality-of-life features for **Geometry Dash 2.2091**, **Geode SDK 6.2.0**, and **Android ARM64**.

Each feature can be enabled or disabled individually in the mod settings.

## Features

### Editor

- **High Detail Triggers** adds a button to the editor pause menu. It selects supported triggers whose relevant target group(s) contain only High Detail objects, allowing you to mark the triggers High Detail as well. Triggers already marked High Detail are skipped.
- **Empty Triggers** adds a button that selects supported triggers whose relevant target group(s) are empty. Group ID `0` and groups with no assigned objects count as empty, making these triggers easy to find and delete.
- **Set Startpos** adds a button that enables Inactive and Online on every Start Position, assigns its percentage as its name if it does not already have one, and selects Start Positions that were changed. Names are not assigned in Platformer levels.
- **Unlimited Object Limit** forces the object limit to be unlimited for every editor level, and reapplies the setting after the game's level save-info update.
- **User Coins Bypass** allows placing and loading more than three User Coins. The vanilla game removes coins beyond the three leftmost when the level is loaded, so the extra coins do not persist as usable coins; the bypass can result in a visually overflowing coin count in the pause menu and endscreen.
- **Multi-Select Custom Delete Fix** fixes the Custom Select/Delete filter and Delete All object button when two or more objects of the same type are selected.

### Level upload options

**More Level Options** adds controls to the level upload settings:

- **2-Player Mode** lets you change the 2-player flag sent to the server, independently of whether the level actually uses 2-player mode.
- **Request Stars** accepts values from 1 to 128; invalid or empty input leaves the value unchanged.
- **Original Level ID** sets the ID used by the level's Original button. The accepted value is zero or a positive integer.
- **Length Type** accepts values from 0 to 5. `0` is Tiny and `5` is Platformer. This changes the length type reported during upload; it does not convert the actual gameplay mode.

The Delete button clears the custom Request Stars and Original Level ID values, restores the level's original Length Type, and restores the original 2-Player Mode state.

### Gameplay and interface fixes

- **Wide Slope Snap Rotate Fix** uses the more accurate 26.565° angle instead of 26° when snapping rotation to wide slopes.
- **Show Editor Button in Retry Menu** adds an editor button to the retry screen when playing a level opened from the editor.
- **Robot/Spider Animation Fix** fixes Robot and Spider dash animations while grounded in Platformer mode. It also corrects the Robot falling animation after speed or size changes while airborne. Some edge cases may remain when those changes occur around zero vertical velocity.
- **Practice Mode Shake Trigger Fix** preserves an active Shake trigger effect across practice-mode respawns. The effect's remaining duration may end early after multiple respawns.
- **Better Comment Cooldown** keeps the comment-writing menu accessible during the 15-second cooldown. The submit action remains blocked until the cooldown ends.
- **No Text Emoji Limit** allows up to 100 emojis in supported text fields. This is client-side only.

## Supported triggers

The High Detail Triggers and Empty Triggers scans support the following trigger types:

| Trigger | Object ID | Target handling |
|---|---:|---|
| Move | 901 | Target Group ID |
| Pulse | 1006 | Target Group ID; only when Target Type is Group |
| Alpha | 1007 | Target Group ID |
| Toggle | 1049 | Target Group ID |
| Rotate | 1346 | Target Group ID |
| Follow | 1347 | Target Group ID or Follow Group ID |
| Animate | 1585 | Target Group ID |
| Touch | 1595 | Target Group ID |
| Count | 1611 | Target ID |
| Stop | 1616 | Target Group ID; skipped when Use ControlID is enabled |
| Instant Count | 1811 | Target ID |
| On Death | 1812 | Target Group ID |
| Follow Player Y | 1814 | Target Group ID |
| Collision | 1815 | Target Group ID |
| Random | 1912 | Both Group IDs are evaluated together; any normal-group outcomes cause the trigger to be ignored |
| Scale | 2067 | Target Group ID |
| Advanced Random | 2068 | All Group IDs are evaluated together; any normal-group outcomes cause the trigger to be ignored |
| Edit Area Move | 3011 | Target Group ID; skipped when Use EID is enabled |
| Edit Area Fade | 3012 | Target Group ID; skipped when Use EID is enabled |
| Edit Area Rotate | 3013 | Target Group ID; skipped when Use EID is enabled |
| Edit Area Tint | 3014 | Target Group ID; skipped when Use EID is enabled |
| Edit Area Scale | 3015 | Target Group ID; skipped when Use EID is enabled |
| Event | 3604 | Target Group ID |
| Spawn Particle | 3608 | Particle Group or Position Group |
| Instant Collision | 3609 | True ID and False ID are evaluated together; any normal-group outcomes cause the trigger to be ignored |
| UI | 3613 | Target Group ID |
| Time Event | 3615 | Target Group ID |
| Reset | 3618 | Target Group ID |
| Re-Target Advanced Follow | 3661 | Target Group ID or Follow Group ID; P1/P2/C options make only Target Group ID relevant; skipped when Target ControlID is enabled |
| Link Visible | 3662 | Target Group ID |
| Spawn | 1268 | Target Group ID; skipped when spawn remaps are present |

The scans run only when their pause-menu buttons are pressed.

## Serialized object properties

The trigger scans read object data through `GameObject::getSaveString()`.

| Property | Serialized key |
|---|---:|
| Object ID | `1` |
| Target Group ID | `51` |
| Pulse Target Type | `52` |
| Group membership | `57` |
| Secondary group (Follow / Spawn Particle) | `71` |
| High Detail | `103` |
| Edit Area Use EID | `255` |
| Re-Target AdvFollow P1 / P2 / C | `138` / `200` / `201` |
| Re-Target AdvFollow Target ControlID | `535` |

## Compatibility

- Geometry Dash: **2.2091**
- Geode SDK: **6.2.0**
- Platform: **Android ARM64**

## Build

The included GitHub Actions workflow builds the **Android64** `.geode` package against Geode SDK 6.2.0.

Push the project to the `main` branch or run the workflow manually from the repository's Actions tab. Download the **LyatenUtils-Android64** artifact and install the `.geode` package in Geode.

For a local build, install the Geode CLI, Android NDK, and Android64 Geode SDK, then run:

```sh
geode build -p android64
```

The resulting package is placed in `build-android64/`.
