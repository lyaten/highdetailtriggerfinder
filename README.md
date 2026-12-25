# HD Trigger Finder — GD 2.2091 / Geode 6.1.0 / Android ARM64

## Current implementation

The scanner builds a map of direct group membership from the current editor level. A group is considered HD-only when it has at least one member and every member is marked High Detail. It then finds supported triggers whose property-51 target Group ID points to one of those groups, deselects the current selection, and selects all matches.

### Supported trigger IDs (strict allow-list)

- 901 — Move
- 1006 — Pulse
- 1007 — Alpha
- 1049 — Toggle
- 1346 — Rotate
- 1585 — Animate
- 1595 — Touch

Pulse (1006) is accepted only when property 52 (`m_pulseTargetType`) equals `1` (`Group`); Channel (`0`) pulses are ignored. Shake (1520) is excluded because it has no target Group ID.

The allow-list is intentionally conservative. Follow (two group operands), Spawn, Color, Count / Instant Count, area, camera, and other specialised trigger families are excluded. This avoids treating a different group operand or a conditional target as a simple direct target.

## Activation

A Geode keybind setting is registered: **Ctrl+Shift+H** by default, configurable in Geode's keybind settings under the editor category. Press it while a level is open in the editor. The mod selects every match in the editor (replacing the prior selection) and reports that the matching triggers are now highlighted. Use the editor selection to see exactly which triggers matched. It does not modify level objects.

## Scope limitations

- Only direct group membership is considered.
- No color-channel analysis, spawn chains, spawn remapping, item-ID logic, area targeting, or indirect effects.
- A target group must contain at least one non-trigger object; empty groups are ignored.
- This is a conservative v1 allow-list, not a claim that every trigger capable of affecting a group is supported.

## Build status

**Not yet a verified installable `.geode` binary.** The source targets Geode 6.1.0 and GD 2.2091 bindings, but it has not been compiled against an Android ARM64 Geode SDK or tested in-game. In particular, compilation and the runtime selection behavior still need device validation.

## References

- Geode v6.1.0 / 2.2091 support: https://github.com/geode-sdk/geode/releases
- Geode keybind settings documentation: https://github.com/geode-sdk/docs/blob/main/mods/settings.md
- 2.2091 bindings: https://github.com/geode-sdk/bindings/blob/main/bindings/2.2091/GeometryDash.bro
- Trigger object ID reference: https://flowvix.github.io/gd-info-explorer/ids
