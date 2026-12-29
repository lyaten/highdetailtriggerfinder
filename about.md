# Lyaten's Utils

This mod adds three options to the editor pause menu:
- **Set Startpos** — enables Inactive and Online for Start Positions and adds percentage names, even if the level's percentage is time-based. They don't get added for platformer levels
- **High Detail Triggers** — finds triggers that target groups in which every object is High Detail, so that you can enable High Detail on the triggers too (or if you're making a ULDM copy you delete them entirely)
- **Empty Triggers** — finds triggers that target nothing or empty groups. They can be safely deleted

**Supported triggers:** Move, Pulse, Alpha, Toggle, Rotate, Follow, Animate, Touch, Count, Stop, Instant Count, On Death, Spawn, Follow Player Y, Collision, Random, Scale, AdvRand, Edit Area Move, Edit Area Fade, Edit Area Rotate, Edit Area Tint, Edit Area Scale, Event, Spawn Particle, Instant Collision, UI, Time Event, Reset, Re-Target AdvFollow, Link Visible

If a Spawn trigger has any spawn remaps in it, it gets skipped, and all group IDs written in any spawn trigger remaps don't qualify for the mod's functions.

This mod also forces the object limit to always be unlimited, so the object limit popups never bother you again.

## Compatibility

- Geometry Dash: 2.2091
- Geode SDK: 6.2.0
- Platform: Android ARM64
