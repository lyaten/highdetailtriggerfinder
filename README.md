# Trigger cleanup and startpos setup

An editor utility for **Geometry Dash 2.2091**, **Geode 6.2.0**, and **Android ARM64**.

This mod adds three buttons to the editor pause menu:

- **High Detail Triggers** selects supported triggers whose relevant target group(s) contain only High Detail objects, so that you can enable High Detail on the triggers too. Triggers already marked High Detail are skipped.
- **Empty Triggers** selects supported triggers whose relevant target group(s) are empty, so you can delete them. Group ID `0` and groups with no assigned objects count as empty.
- **Set Startpos** enables the Inactive and Online options on every Start Position, assigns its percentage as a name if it does not already have one, and selects Start Positions that were changed. Names are not assigned in Platformer levels.

The scans are run only when their pause-menu buttons are pressed.

The mod also enables the unlimited object limit for every editor level regardless of object count, and reapplies them after the game's level save-info update.

## Supported triggers

| Trigger | Object ID | Target handling |
|---|---:|---|
| Move | 901 | Target Group ID |
| Alpha | 1007 | Target Group ID |
| Toggle | 1049 | Target Group ID |
| Rotate | 1346 | Target Group ID |
| Animate | 1585 | Target Group ID |
| Touch | 1595 | Target Group ID |
| Pulse | 1006 | Target Group ID; only when Target Type is Group |
| Stop | 1616 | Target Group ID |
| Follow Player Y | 1814 | Target Group ID |
| Reset | 3618 | Target Group ID |
| On Death | 1812 | Target Group ID |
| Follow | 1347 | Target Group ID or Follow Group ID |
| Re-Target Advanced Follow | 3661 | Target Group ID or Follow Group ID; P1/P2/C options make only Target Group ID relevant; skipped when Target ControlID is enabled |
| Scale | 2067 | Target Group ID |
| Collision | 1815 | Target Group ID |
| Event | 3604 | Target Group ID |
| UI | 3613 | Target Group ID |
| Time Event | 3615 | Target Group ID |
| Link Visible | 3662 | Target Group ID |
| Spawn Particle | 3608 | Particle Group or Position Group |
| Instant Collision | 3609 | True ID and False ID are evaluated together; normal-group outcomes cause the trigger to be ignored |
| Count | 1611 | Target ID |
| Instant Count | 1811 | Target ID |
| Edit Area Move | 3011 | Target Group ID; skipped when Use EID is enabled |
| Edit Area Fade | 3012 | Target Group ID; skipped when Use EID is enabled |
| Edit Area Rotate | 3013 | Target Group ID; skipped when Use EID is enabled |
| Edit Area Tint | 3014 | Target Group ID; skipped when Use EID is enabled |
| Edit Area Scale | 3015 | Target Group ID; skipped when Use EID is enabled |

Pulse triggers targeting channels are ignored. Follow and Spawn Particle use either of their two relevant group IDs: an empty group is sufficient for the Empty Triggers scan, and a High Detail group is sufficient for the HD Triggers scan. Re-Target Advanced Follow follows the same either-group rule unless P1/P2/C is active, in which case only Target Group ID is checked. It is completely ignored when Target ControlID is enabled. Instant Collision requires both outcomes to be either High Detail or empty; if either outcome targets a normal group, it is ignored.

Edit Area triggers are completely ignored when their serialized **Use EID** property is enabled.

## Serialized object properties

The mod reads object data through `GameObject::getSaveString()`.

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

## Build

The included GitHub Actions workflow builds the **Android64** `.geode` package against **Geode SDK 6.2.0**.

Push the project to the `main` branch or run the workflow manually from the repository's Actions tab. Download the `HDTriggerFinder-Android64` artifact and install the `.geode` package in Geode.

For a local build, install the Geode CLI, Android NDK, and Android64 Geode SDK, then run:

```sh
geode build -p android64
```

The resulting package is placed in `build-android64/`.
