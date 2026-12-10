# FaberLive In-Game Overlay Theme Specification (`schema_version = 1`)

FaberSuite discovers every subfolder inside `Suite/OverlayThemes/` that contains a `theme.toml` file.
Overlay themes affect **only the `[Alt+F1]` In-Game FaberLive Overlay** (never the main Desktop Hub).

To create a custom theme or build a theme editor tool:
1. Duplicate any existing folder in `Suite/OverlayThemes/` (for example, copy `Halo_CE_Classic/` to `My_Custom_Theme/`).
2. Edit `theme.toml`, swap PNG bitmaps in `bitmaps/`, or add `.ttf`/`.otf` font files in `fonts/`.
3. Click **REFRESH** inside the Theme Picker (or press `[T]` inside the overlay) to hot-reload live.

## Sections in `theme.toml`

- `schema_version = 1`
- `[meta]`
  - `name`: Full theme display name
  - `short_name`: Compact pill/footer label
  - `author`: Creator attribution
  - `version`: SemVer string (e.g. `"1.0.0"`)
  - `description`: One-line description shown in the Theme Picker
- `[layout]`
  - `corner_radius` (float): Panel & card corner radius in px (`0`..`28`)
  - `panel_padding` (float): Inner padding in px (`8`..`32`)
  - `tab_height` (float): Top navigation tab height (`26`..`44`)
  - `overlay_alpha` (int): Backing scrim alpha (`0`..`255`)
  - `scanline_alpha` (int): Subtle hologram scanline opacity (`0`..`40`)
  - `use_9slice_bitmaps` (bool): When `true`, panels & buttons render the 9-slice PNGs in `[bitmaps.*]`
- `[fonts]`
  - `regular`, `bold`, `title`: Relative paths to `.ttf` / `.otf` files inside the theme folder (leave empty `""` to inherit Suite defaults)
- `[palette]`
  - `#RRGGBB` or `#RRGGBBAA` hex colors:
    `bg`, `chrome`, `panel`, `surface`, `border`, `primary`, `secondary`, `text`, `muted`, `accent_ok`, `accent_warn`, `accent_err`
- `[bitmaps.<slot>]`
  - Slots: `panel_bg`, `panel_header`, `tab_idle`, `tab_active`, `button_idle`, `button_hover`, `button_active`, `card_bg`, `input_bg`, `divider`
  - Keys per slot: `file` (relative PNG path), `left`, `right`, `top`, `bottom` (9-slice insets in source pixels)
- `[blocks.<id>]`
  - Block IDs: `header_title`, `header_status`, `tab_bar`, `profile_card`, `friends_list`, `chat_log`, `packs_list`, `customize_panel`, `theme_picker`, `footer_bar`
  - Optional keys per block: `font` (`"regular"|"bold"|"title"`), `font_size` (int), `color` (hex), `bg_color` (hex), `border_color` (hex), `radius` (float)
- `[strings]`
  - Custom display labels for every menu & tab:
    `title`, `tab_profile`, `tab_customize`, `tab_friends`, `tab_packs`, `tab_stats`, `tab_chat`, `tab_themes`, `close_btn`, `guide_btn`
