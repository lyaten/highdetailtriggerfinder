# Lyaten's Utils

A vibecoded collection of editor utilities, fixes, and quality-of-life features for Geometry Dash.

## Editor buttons
- **Set Startpos** — enables Inactive and Online for Start Positions and adds percentage names, even if the level's percentage is time-based. They don't get added for platformer levels. Affected start positions get selected.
- **High Detail Triggers** — finds triggers that target groups in which every object is High Detail, so you can mark the triggers High Detail too
- **Empty Triggers** — finds triggers that target nothing or empty groups. They can be safely deleted

**Supported triggers:** Move, Pulse, Alpha, Toggle, Rotate, Follow, Animate, Touch, Count, Stop, Instant Count, On Death, Spawn, Follow Player Y, Collision, Random, Scale, AdvRand, Edit Area Move, Edit Area Fade, Edit Area Rotate, Edit Area Tint, Edit Area Scale, Event, Spawn Particle, Instant Collision, UI, Time Event, Reset, Re-Target AdvFollow, Link Visible.

If a Spawn trigger has any spawn remaps in it, it gets skipped, and all group IDs written in any spawn trigger remaps don't qualify for the mod's functions.

## More Level Options

This feature adds controls to the level upload options menu for:
- **2-Player Mode** — Changes the 2-player flag reported to the server, even if the level doesn't use 2-player mode.
- **Request Stars** — Sets a requested star value from 1 to 128.
- **Original Level ID** — Sets the level ID opened by the Original button.
- **Length Type** — Sets the length type from 0 (Tiny) to 5 (Platformer), without changing the actual gameplay length or mode.

## Other features

- **User Coins Bypass** — Allows placing more than 3 user coins in levels. The 3 leftmost coins are kept and the rest get removed by the vanilla game upon level load, so the only result is a harmless visually overflowing coin count in the pause menu and endscreen.
- **Unlimited Object Limit** — Forces the object limit to always be unlimited for every editor level.
- **Multi-Select Custom Delete Fix** — Fixes the Custom Select/Delete filter and Delete All Object buttons not working if two or more of the same object are selected.
- **Wide Slope Snap Rotate Fix** — Uses 26.565° instead of 26° when snapping rotation to wide slopes.
- **Show Editor Button in Retry Menu** — Adds an editor button to the retry screen for editor levels.
- **Robot/Spider Animation Fix** — Fixes dash animations while grounded in Platformer mode and Robot falling animations after speed or size changes.
- **Practice Mode Shake Trigger Fix** — Preserves active Shake trigger effects after respawning in practice mode.
- **Better Comment Cooldown** — Keeps the comment writing menu accessible during the 15-second cooldown. Submit button doesn't work until it finishes.
- **No Text Emoji Limit** — Allows using/showing more than 5 emojis in all supported text fields. Clientside only.

All features can be toggled individually in the mod settings.

## Compatibility

- Geometry Dash: 2.2091
- Geode SDK: 6.2.0
- Platform: Android ARM64
