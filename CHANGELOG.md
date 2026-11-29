# Changelog

All notable changes to Vital-Sense will be documented in this file.

## [0.2.6] - 2026-11-29
### Changed
- Relation circles default to 13 px, about 60% of the previous size, and 70% opacity.
- Relation circles are created on the MyGUI `Back` layer so Kenshi's windows paint over them, and a circle is hidden when its center hits a visible game widget.

### Added
- `relation_circle_size` and `relation_circle_opacity` in the config files, the Mod Hub, and the startup log.

## [0.2.5] - 2026-11-29
### Fixed
- Relation circles load their textures with the same names as the KO icons, including the bare filename in the GUI resource group, and retry if the texture is not ready yet.

### Added
- `highlight_mode` (`toggle` or `hold`, default `toggle`) so the highlight key can stay on after a press. It gates the KO markers, bounty symbols, character tint, and relation circles.

## [0.2.4] - 2026-11-29
### Added
- Relation circles for conscious, on-screen characters while the highlight key is held. Squad is blue, enemies are red, allies are green, neutrals blend from red through yellow to green by faction relation, and faction diplomats are purple.
- Config and Mod Hub controls for the master toggle, each category, colors, filled or ring style, size, and height offset.

## [0.2.3] - 2026-05-05
### Changed
- Improved marker text readability with a black outline around status and bounty labels.
- Reduced highlight overhead in dense scenes by reusing unchanged tint state, backing off probe refreshes when many characters are nearby, and avoiding redundant marker UI updates.
- Reduced diagnostic log noise while debug logging remains enabled, especially repeated animal probe samples.

## [0.2.0-alpha.2] - 2026-04-25
### Added
- Expanded Emkejs Mod Core Mod Hub coverage to the full config surface, including grouped sections, color rows, bounded text rows, and hover hints on supported core builds.

### Changed
- Reduced highlight overhead in dense scenes by caching tint sync work, marker visuals, and repeated not-downed probe results instead of rebuilding them every active frame.

## [0.2.0-alpha.1] - 2026-03-26
### Added
- Configurable per-character body tint highlighting for downed targets, including squad and bounty-only controls.
- Full Emkejs Mod Core Mod Hub coverage for the config surface, including grouped bool, int, keybind, select, text, and color rows with hover hints on supported core builds.
- `highlight_key` plus optional `CTRL` / `SHIFT` / `ALT` modifiers, with `UNBOUND` support and migration from deprecated `only_when_alt_held`.

### Changed
- Shared build scripts and Mod Hub SDK consumption now follow the current shared consumer workflow.

### Fixed
- Tint stability across reloads and animal material restore paths.

## [0.1.0-alpha.2] - 2026-03-02
- Added configurable bounty marker support for downed targets and live on-screen targets with bounty.
- Added live bounty-only display mode (`$`) in addition to downed bounty markers, with stable anchor control via `bounty_symbol_live_anchor_y_offset_cm`.
- Added bounty symbol configuration: custom symbol text, symbol placement before icon/text, and show bounty symbol on all characters.
- Added configurable bounty icon glow support (`show_bounty_glow`).

## [0.1.0-alpha.1] - 2026-02-24
- Reset repository to a clean Vital Sense plugin base.
- Removed legacy feature implementation and related release artifacts.
