## Vital Sense

Vital-Sense is a RE_Kenshi native plugin that highlights downed characters with state markers, optional body tint, and configurable bounty indicators. While the highlight key is held it also draws a filled or ringed circle above every conscious, on-screen character, colored by how that character stands with the player. Downed characters keep the existing markers and do not also get a circle.

## Setup
Clone normally. Shared build scripts are tracked in `tools/build-scripts` via `git subtree`, so no build-script submodule init step is required.

This repo tracks the current Emkejs Mod Core consumer SDK through the `tools/mod-hub-sdk` submodule. Initialize it with `git submodule update --init --recursive -- tools/mod-hub-sdk`.

1) Open a PowerShell terminal in this repo.
2) (Optional) Create `.env` from `.env.example` to set local paths.
3) Source the env script:
   - `. .\scripts\setup_env.ps1`

This sets:
- `KENSHILIB_DEPS_DIR`
- `KENSHILIB_DIR`
- `BOOST_INCLUDE_PATH`

## Mod Hub SDK Sync
Sync and validate the pinned Mod Hub SDK with:

```bash
./scripts/sync-mod-hub-sdk.sh
```

Use `--skip-pull` for validation-only mode when you only want to check the currently checked out SDK revision.

## Build
You can build in Visual Studio, or via the script below. The project uses the Visual C++ 2010 toolset (`v100`).

### Prerequisites
- Visual Studio with the Visual C++ 2010 x64 compilers (`PlatformToolset` `v100`). `scripts\build-deploy.ps1` finds MSBuild through `vswhere`.
- [KenshiLib_Examples_deps](https://github.com/BFrizzleFoShizzle/KenshiLib_Examples_deps), cloned with Git LFS (a zip download skips the Boost archive). After clone, run `Setup.bat` in that folder. It must contain `KenshiLib\` (headers and `Libraries\KenshiLib.lib`) and `boost_1_60_0\`.
- The default dependency folder is next to this repo: `..\_deps\KenshiLib_Examples_deps`. To use another location, copy `.env.example` to `.env` and set `KENSHILIB_DEPS_DIR`, `KENSHILIB_DIR`, and `BOOST_INCLUDE_PATH`.
- The Mod Hub SDK submodule: `git submodule update --init --recursive -- tools/mod-hub-sdk`
- RE_Kenshi already installed in the Kenshi folder you deploy into.

### Scripted build + deploy
From this repo in PowerShell:

```powershell
. .\scripts\setup_env.ps1
.\scripts\build-deploy.ps1 -KenshiPath "D:\SteamLibrary\steamapps\common\Kenshi" -Configuration Release -Platform x64
```

`-PlatformToolset v100` is already the script default.

Optional parameters:
- `-KenshiPath "D:\SteamLibrary\steamapps\common\Kenshi"`
- `-Configuration "Release"`
- `-Platform "x64"`

## Deploy layout
Mod data folder name: `Vital-Sense`

After deploy, expected files:
- `[Kenshi install dir]\mods\Vital-Sense\Vital-Sense.mod`
- `[Kenshi install dir]\mods\Vital-Sense\RE_Kenshi.json`
- `[Kenshi install dir]\mods\Vital-Sense\Vital-Sense.dll`
- `[Kenshi install dir]\mods\Vital-Sense\mod-config.json`
- `[Kenshi install dir]\mods\Vital-Sense\mod-config.defaults.json`
- `[Kenshi install dir]\mods\Vital-Sense\gui\gfx\` (state icons plus `relation_circle_filled_64px.png` and `relation_circle_ring_64px.png`)

## Config
`mod-config.json` controls marker rendering and bounty symbol behavior. `mod-config.defaults.json` is read first when it is present, and keys in `mod-config.json` override it.

Current keys:
- `enabled` (bool): master toggle.
- `update_interval_ms` (number): KO target refresh interval.
- `highlight_key` (string): primary key that gates KO highlights, bounty markers, character tint, and relation circles. Use `UNBOUND` for always-on, default `ALT`.
- `highlight_mode` (string): `toggle` or `hold`. Default `toggle`. Toggle flips the highlights on each key press and ignores key repeat. Hold shows them only while the key is down.
- `highlight_key_require_ctrl` (bool): require `CTRL` with `highlight_key`.
- `highlight_key_require_shift` (bool): require `SHIFT` with `highlight_key`.
- `highlight_key_require_alt` (bool): require `ALT` with `highlight_key`.
- `max_highlight_distance_m` (number): max horizontal distance from camera center for KO highlights (default `3500`).
- `show_icons` (bool): show state icons.
- `show_text` (bool): show state text (`ZZ`, `RC`, `DY`, `PD`, `DE`).
- `show_bounty_glow` (bool): show bounty glow.
- `show_bounty_symbol` (bool): show bounty symbol text using tier colors.
- `debug_log_diagnostics` (bool): enable extra runtime diagnostics.
- `debug_log_texture_info` (bool): log custom icon texture resolution details.
- `enable_character_tint` (bool): enable experimental per-character shader tint highlight (default `true`).
- `character_tint_include_squad` (bool): tint conscious squadmates too when character tint is enabled (default `true`).
- `character_tint_include_bounty_only` (bool): also tint non-downed bounty-only targets (default `false`).
- `character_tint_force_depth_override` (bool): force tint to render through depth when supported by the shader (default `true`).
- `show_bounty_symbol_on_all_characters` (bool): when true, bounty symbol is also shown for non-downed on-screen targets with bounty.
- `bounty_symbol` (string): symbol text (for example `B` or `$`).
- `bounty_symbol_size_px` (number): base bounty symbol font height (`$` gets a small automatic readability bump, and higher tiers scale up slightly).
- `bounty_symbol_position` (string): `before_state_icon` or `before_state_text`.
- `bounty_symbol_live_anchor_y_offset_cm` (number): vertical world-anchor offset for live/non-downed `$` marker (stable across scroll/zoom), default `420`, max `20000`.
- `bounty_tier_trivial_max`, `bounty_tier_low_max`, `bounty_tier_modest_max`, `bounty_tier_notable_max`, `bounty_tier_high_value_max`, `bounty_tier_elite_max` (number): ascending tier boundaries.
- `bounty_color_trivial_hex`, `bounty_color_low_hex`, `bounty_color_modest_hex`, `bounty_color_notable_hex`, `bounty_color_high_value_hex`, `bounty_color_elite_hex`, `bounty_color_legendary_hex` (hex string): per-tier bounty symbol colors (`#RRGGBB` or `#RRGGBBAA`).
- `enable_unconscious`, `enable_recovery_coma`, `enable_dying`, `enable_playing_dead`, `enable_dead` (bool): per-state visibility toggles.
- `unconscious_text`, `recovery_coma_text`, `dying_text`, `playing_dead_text`, `dead_text` (string): per-state text labels.
- `unconscious_text_size_px`, `recovery_coma_text_size_px`, `dying_text_size_px`, `playing_dead_text_size_px`, `dead_text_size_px` (number): per-state text sizes.
- `enemy_color_hex`, `ally_color_hex`, `squad_color_hex` (hex string): relation colors.
- `unconscious_icon_texture`, `recovery_coma_icon_texture`, `dying_icon_texture`, `playing_dead_icon_texture`, `dead_icon_texture` (string): per-state icon textures.
- `unconscious_icon_size_px`, `recovery_coma_icon_size_px`, `dying_icon_size_px`, `playing_dead_icon_size_px`, `dead_icon_size_px` (number): per-state icon sizes.
- `show_relation_circles` (bool, default `true`): master toggle for conscious-character circles. They use the same highlight key and `max_highlight_distance_m` as the KO markers.
- `show_relation_circle_squad`, `show_relation_circle_enemy`, `show_relation_circle_ally`, `show_relation_circle_neutral`, `show_relation_circle_diplomat` (bool, default `true`): per-category toggles.
- `relation_circle_neutral_use_gradient` (bool, default `true`): color neutrals from the low color at relation -100, through the zero color at 0, to the high color at +100. Turn off to use `relation_circle_neutral_color_hex` for every neutral.
- `relation_circle_style` (string): `filled` or `ring`. Default `filled`.
- `relation_circle_size` (number, default `13`, range 8-128): circle size in pixels, about 60% of the previous 22 px default. An older `relation_circle_size_px` value is still read when `relation_circle_size` is absent.
- `relation_circle_opacity` (number, default `0.70`, range 0.0-1.0): circle opacity. Mod Hub edits this as a percent from 0 to 100.
- `relation_circle_y_offset_cm` (number, default `260`, range 0-20000): height above the character origin. The KO head anchor is about 200 cm, so 260 cm sits just above it.
- `relation_circle_squad_color_hex` (default `#0000FF`), `relation_circle_enemy_color_hex` (default `#FF0000`), `relation_circle_ally_color_hex` (default `#00FF00`), `relation_circle_diplomat_color_hex` (default `#AA33FF`): category colors, `#RRGGBB` or `#RRGGBBAA`.
- `relation_circle_neutral_low_color_hex` (default `#FF0000`), `relation_circle_neutral_zero_color_hex` (default `#FFFF00`), `relation_circle_neutral_high_color_hex` (default `#00FF00`): gradient endpoints.
- `relation_circle_neutral_color_hex` (default `#FFFF00`): flat neutral color used when the gradient is off.

Relation checks are cached and refreshed about once a second, and the scan does no work while the highlight key is up or the circles are disabled. At most 256 circles are drawn, keeping the nearest characters. A character who is dead, unconscious, knocked out, or playing dead never gets a circle, even if that KO marker is turned off. Conscious bounty targets can show both the bounty symbol and a circle.

## Mod Hub Menu Integration
Vital Sense now registers supported settings with the `Emkejs-Mod-Core` Mod Hub using the current public consumer SDK/helper flow tracked in `tools/mod-hub-sdk`.

- Namespace: `emkej.qol`
- Mod ID: `vital_sense`

Behavior:
- If Mod Hub is available, supported bool/int/keybind/select/text/color settings can be changed in the hub and are persisted back to `mod-config.json`.
- Vital Sense now exposes the full plugin config surface in Mod Hub, including `highlight_key`, modifier toggles, bounty tier maxima/colors, tint controls, update interval, debug flags, per-state label text/size, and per-state icon texture/size settings.
- `bounty_symbol`, the per-state status labels (`unconscious_text`, `recovery_coma_text`, `dying_text`, `playing_dead_text`, `dead_text`), and the per-state icon textures are exposed as bounded text rows, and `bounty_symbol_position` is exposed as a select row.
- Relation colors and bounty-symbol tier colors are exposed as color rows. Bounty tier rows edit RGB only; any existing alpha stays unchanged.
- On section-aware Mod Hub builds, the settings render as six collapsible sections under `Vital Sense`: `Core`, `States`, `Bounty`, `Tint & relation colors`, `Relation circles`, and `Advanced`. Core includes the highlight key and highlight mode. The relation-circle section includes the master toggle, per-category toggles, filled/ring style, size, height offset, and the circle colors.
- On Mod Hub builds with hover-hint V2 row support, supported bool/keybind/select/text rows also show Vital Sense-specific hover tooltips. Older builds keep the same settings but fall back to the older row types without custom hover hints.
- On older Mod Hub builds that do not understand nested sections yet, Vital Sense still registers one flat settings page in the same order.
- If Mod Hub is unavailable or registration fails, the plugin falls back to file-only config behavior.

## License
This project is licensed under the GNU General Public License v3.0.
The original Vital Sense plugin is by Emkej8. It uses KenshiLib, which is released under GPLv3.

Relation-circle classification follows Character Highlight by BFrizzleFoShizzle (GPL-3.0, https://github.com/BFrizzleFoShizzle/KenshiLib_Examples) and the once-per-second relation cache from the Mod Config Menu fork by xxxLEOPARDxxx (GPL-3.0, https://www.nexusmods.com/kenshi/mods/2233). Faction diplomats are detected with Kenshi's diplomatic-status flag, so diplomats added by other mods are included.
