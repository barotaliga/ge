# One menu for every game: the tree

The contents of `menu_modern 1` (row M169), approved by the owner on 2026-12-31; the rows of `docs/goals/M169.md` say what is built. Start point: Quake III's menu. Added: what is new in Wolfenstein's. Hierarchy and short names: checked against Counter-Strike 2's settings.

**How to read the tables**

- **Mode**: S = shown in Simple and Advanced. A = Advanced only.
- **C** after the mode = dimmed while Quality is Classic. The row then says "Classic".
- **Games**: empty = every game. Q = Quake, QW = QuakeWorld, Q2 = Quake II, Q3 = Quake III, W = Wolfenstein.
- **new** in the setting column = no such setting today; it belongs to part e and is not shown until it works.

## 1. Rules

1. The value says what the name doesn't have to: *Anti-Aliasing: FSR 2*, not *FSR 2 temporal anti-aliasing quality mode*. A name is at most 22 letters, a value at most 14.
2. Every row has one line of help at the foot of the page, so the name can stay short.
3. A row that does nothing in a game is not shown in that game. The order of the others never changes.
4. A row that exists but can't be changed now is dimmed, and its value says why: *Classic*, *Ruleset*, *Server*, *Restart*.
5. Simple is the default. The switch stands at the foot of every settings page and is remembered. Simple never hides a changed setting: a page with changed Advanced rows says how many.
6. At most two steps from Settings to any row.
7. Same names in every game. Words that belong to a game (Arena, Reckoning) stay only for maps, modes and items.
8. The tree is written once. A game adds its own rows at marked places and draws all of it in its own letters, frames and sounds.

## 2. Top level

### Main menu

| Row | Opens |
|---|---|
| Single Player | New Game, Load, Save, Training or Skirmish where the game has them |
| Multiplayer | Join, Host, Ranked |
| Demos | the demo browser; films (Q3 W) and credits are here too |
| Remix | what is mixed in from other games |
| Settings | everything the player sets for themselves |
| Change Game | Quake, QuakeWorld, Quake II, Quake III, Wolfenstein, mission packs, mods |
| Quit | |

### ESCAPE in a match

| Row | Shown when |
|---|---|
| Resume | always, first |
| Team / Class | team modes; class in W |
| Vote | the server allows votes; the game's own list (W: map, kick, game type, restart, next map, start, reset, swap teams) |
| Bots | you host, or the server lets you |
| Server | on a server: its info, rules and settings |
| Save, Load | single player |
| Restart | single player, or you host |
| Settings | always |
| Leave | always |
| Quit | always |

### Single Player

| Row | Values | Games |
|---|---|---|
| Continue | the latest save | Q Q2 W |
| New Game | episode or unit (not W), then difficulty, by picture | |
| Skirmish | map, bots, rules | Q3, and later the others |
| Load / Save | slots with picture, map, time | not Q3 |
| Awards | tiers and medals | Q3 |

Difficulty keeps each game's own words (*Hurt Me Plenty*, *Nightmare*). They are part of the game.

### Multiplayer

| Row | What |
|---|---|
| Join | the server browser: servers, favourites, recent, LAN, friends, search, *Join by Address* |
| Host | map by picture, then the rules below |
| Ranked | 1on1, 2on2, Stop Looking (where offered: Q QW Q2) |

**Host**

| Name | Values | Mode | Games |
|---|---|---|---|
| Mode | the game's own modes | S | |
| Map | by picture | S | |
| Players | 2 to 32 | S | |
| Bots | 0 to 31 (Q3: each slot by name and skill; W: fill up to N players) | S | |
| Bot Skill | the game's words | S | with bots |
| Time Limit | Off, minutes; W also The Map's | S | |
| Frag Limit / Capture Limit / Rounds | Off, number | S | by mode; not W |
| Reinforcements: Axis, Allied | The Map's, 5 to 60 s | S | W |
| Lives | No Limit, 1 to 10 | S | W |
| Even Teams | Off, On | S | W |
| Voting | what may be voted on | A | W |
| Friendly Fire | Off, On | S | team modes |
| Name, Password | text | S | |
| Visible | Everyone, LAN, Invite | S | |
| Lobby | Off, On | A | |
| Run As | This Window, Dedicated | A | |
| Pure | Off, On | A | |
| More Rules | the game's own flags (Q2: falling damage, weapons stay, quad drop...) | A | Q2 W |
| Start / Stop | | S | |

## 3. Settings

The pages, in order:

**Player · Video · Audio · Controls · Game · HUD · Crosshair · Online**, and at the foot **Search**, **Simple / Advanced**, **Reset**, **Configs**.

Counter-Strike 2 has Video, Audio, Game, Keyboard/Mouse and, since September 2026, Crosshair/Scopes. Ours are the same names and order, with Player first (as in Quake III), and HUD and Online taken out of Game because CS2's Game page is far too long.

### 3.1 Player

| Name | Values | Setting | Mode | Games |
|---|---|---|---|---|
| Name | text | `name` | S | |
| Model | by picture | the game's own | S | Q2 Q3 |
| Skin | by picture | `skin` | S | QW Q2 Q3 |
| Shirt, Trousers | 14 colours | `topcolor`, `bottomcolor` | S | Q QW |
| Rail Colour | colours | the game's own | S | Q3 |
| Hand | Right, Left, Centre | `hand` | S | Q2 |
| Handicap | None, 95 to 5 | `handicap` | A | Q3 |
| Clan Tag | Show, Hide | `hud_names_short` | A | |
| Enemy Skin | Their Own, a skin | `enemyskin` | A | QW |
| Team Skin | Their Own, a skin | `teamskin` | A | QW |
| Same Model | Off, On | `cg_forcemodel` | A | Q3 |
| Account | log in, name, ranked record | the account page | S | where offered |

A turning figure with the held weapon stands beside the rows in every game.

### 3.2 Video

Top of the page:

| Name | Values | Setting | Mode |
|---|---|---|---|
| **Quality** | Classic, Low, Medium, High, Very High, Ultra, Auto, Custom | `r_quality` | S |
| Renderer | Software, OpenGL | `vid_ref` | S, only while Quality is Classic |
| Display Mode | Window, Borderless, Fullscreen | `vid_fullscreen` | S |
| Display | 1, 2, ... | `vid_display` | S, with more than one display |
| Aspect Ratio | those the display has | narrows Resolution | S |
| Resolution | the display's list | `vid_resolution`; in a window `vid_geometry` | S |
| Refresh Rate | those of the resolution | `vid_resolution` | S, in Fullscreen |
| Apply | | shows the choice and asks to keep it, going back by itself after 15 seconds | S |
| Brightness | slider with a test picture | `gamma` | S |
| Field of View | 80 to 130 | `fov` | S |
| V-Sync | Off, On | `vid_vsync` | S |
| Max FPS | Off, 60 to 500, Display | `cl_maxfps`, `cl_maxfps_hz` | S |
| Max FPS in Menus | Same, 30 to 240 | new | A |
| Low Latency | Off, On, Variable Refresh | `vid_lowlatency` | S |
| Frame Generation | Off, On | `vid_framegen` | A |
| HDR | Off, On | `vid_hdr` | S |
| Show FPS | Off, On, Graph | `scr_showfps` | S |

The rows from Display Mode to Apply are the engine's (`engine/ui/screen_rows.hpp`), put on the page by
`games/shooters_edge/menu/screen_page.hpp`. Window Frame (`vid_noborder`, advanced) is the title and the
edges of a window. Reset leaves the screen as it is.

*Custom* appears by itself once a graphics row differs from the preset. It can't be picked.

**Graphics** (sub-page; nearly every row here is set by Quality)

| Name | Values | Setting | Mode |
|---|---|---|---|
| Render Scale | 25, 50, 75, 100 % | `r_scale` | S C |
| Anti-Aliasing | Off, TAA, FSR 2, MetalFX (FSR 1 under 100 % scale) | `r_scale_smooth` | S C |
| Sharpening | 0 to 100 % | `r_scale_sharpen` | A C |
| Textures | Original, Enhanced | `r_textures_upscale` | S C |
| Texture Filter | Nearest, Smooth, 2x to 16x | `r_texturemode`, `r_anisotropy` | S |
| Surface Depth | Off, Bumps, Deep | `r_relief`, `r_parallax` | A C |
| Lighting | Original, Live | `r_living`, `r_lamps` | S C |
| Shadows | Off, Low, Medium, High | `r_shadows_live`, `_quality` | S C |
| Shadow Lights | 4 to 16 | `r_shadows_lights` | A C |
| Rocket Shadows | Off, Soft, Bold | `r_fx_lights_bold` | A C |
| Contact Shadows | Off, On | `r_ao` | A C |
| Ray Tracing | Off, Shadows, Reflections, All | `r_raytrace` | A C |
| Reflections | Off, On | `r_reflections` | S C |
| Glass | Low, Medium, High | `r_glass` | A C |
| Water | Off, Low, Medium, High | `r_water`, `_quality` | S C |
| Sky | Off, Low, Medium, High | `r_skies`, `_quality` | A C |
| Fog | Off, On | `r_fog` | A C |
| Bloom | Off, On | `r_bloom` | S C |

**Effects** (sub-page; most rows are set by Quality; W has no Lava and Slime, Teleporters, Powerups or Heat Haze)

| Name | Values | Setting | Mode |
|---|---|---|---|
| Blood | Off, Original, Low, Normal, High | `r_blood`, `r_blood_amount` | S C |
| Bodies and Gibs | Off, On | `cl_deadbodyfilter`, `cl_gibfilter` | S |
| Ragdolls | Off, On | `v_ragdoll` | S C |
| Explosions | Original, New | `r_explosions`, `r_trails` | S C |
| Bullet Hits | Original, New | `r_hits`, `r_decals` | A C |
| Shells | Off, On | `r_shells` | A C |
| Muzzle Smoke | Off, On | `r_muzzleflash_smoke` | A C |
| Lava and Slime | Original, New | `r_lava`, `r_slime` | A C |
| Teleporters | Original, New, Window | `r_teleports`, `r_teleports_view` | A C |
| Powerups | Original, New | `r_powerups` | A C |
| Lamp Glow (W) | Off, Near, Always | `cg_coronas` | A |
| Particles (W) | Off, On | `cg_wolfparticles` | A |
| Heat Haze | Off, On | `r_heathaze` | A C |
| Particle Size | 1x to 4x | `r_particles_scale` | A |
| Flashlight | Off, Auto, On | `r_flashlight` | S C |
| Flashlight Look | brightness, width, colour | `r_flashlight_brightness`, `_width`, `_kelvin` | A C |

### 3.3 Audio

| Name | Values | Setting | Mode | Games |
|---|---|---|---|---|
| Volume | 0 to 100 | `volume` | S | |
| Effects | 0 to 100 | `s_effectsvolume` | S | |
| Music | 0 to 100 | `bgmvolume` | S | |
| Ambience | 0 to 100 | `s_ambientvolume` | A | |
| Output | the system's list | `s_device` | S | |
| Headphones | Off, On | `s_hrtf` | S | |
| Sounds | Original, Enhanced | `s_upscale` | A | |
| Room Echo | Off, On | `s_acoustics` | A | |
| Muffled Underwater | Off, On | `s_underwater` | A | |
| In Background | Play, Mute | `s_autofocus` | S | |
| Chat Sound | Off, All, Team | `s_chat` | A | |
| Footsteps | Off, On | `cl_footsteps` | A | Q2 |
| **Voice Chat** | Off, On | `cl_voip` | S | |
| Voice Volume | 0 to 100 | `voice_volume` | S | |
| Microphone | Hold Key, When Speaking, Always | `voice_mode` | S | |
| Mic Sensitivity | slider; the meter is beside Mic Test | `voice_threshold` | A | |
| Mic Device | the microphones plugged in | `voice_device` | S | |
| Mic Test | Off, On, with the meter | `voice_test` (a command) | S | |

### 3.4 Controls

**Mouse** (top of the page)

| Name | Values | Setting | Mode | Games |
|---|---|---|---|---|
| Sensitivity | number and slider | `sensitivity` | S | |
| Zoom Sensitivity | Same, Matched | `m_autosens` | S | |
| Invert | Off, On | `m_invert` | S | |
| Raw Input | Off, On | `m_raw` | A | |
| Smoothing | Off, On | `m_filter` | A | |
| Acceleration | Off, amount | `m_accel` | A | |
| Menu Pointer | Original, 1 to 3 | `m_pointer` | A C | |

**Keys**: one list with headings, the same headings and names in every game, only the rows the game has.

| Heading | Rows |
|---|---|
| Movement | Forward, Back, Left, Right, Jump / Up, Crouch / Down, Walk, *Sprint (W)*, *Lean Left, Lean Right (W)*, *Grapple*, *Kick (W)* |
| Weapons | Fire, *Alternate Weapon (W)*, *Reload*, Next, Previous, Last, one row for each weapon by name (W: its ten banks, with *Next in Bank* and *Previous in Bank*), *Drop (W multiplayer, Q2)* |
| Items | Use (Activate in W), *Use Item (Q3 W)*, *Next Item, Previous Item (W)*, *Inventory (Q2)*, *Notebook (W single player)*, *Cyanide (W)* |
| View | Zoom (W: Binoculars), *Zoom In, Zoom Out (W)*, Scores, Flashlight |
| Saves | *Quicksave, Quickload* (single player) |
| Chat | Say, Say Team, *Quick Chat (W multiplayer)*, Talk, Talk Team, Talk Nearby |
| Match | Ready, *Team / Class*, Vote Yes, Vote No, Screenshot, Console |
| Demos | Play / Pause, Back, Forward, Next Player |
| Old Keys (Advanced) | Turn Left, Turn Right, Look Up, Look Down, Centre View, Sidestep, Mouse Look |

A key already in use says which row it is taken from, and asks.

**Behaviour**

| Name | Values | Setting | Mode |
|---|---|---|---|
| Always Run | Off, On | `cl_run` | S |
| Crouch (not in Quake), Walk, Zoom | Hold, Toggle | `cl_crouch_toggle`, `cl_walk_toggle`, `cl_zoom_toggle` | S |

### 3.5 Game

**Weapon**

| Name | Values | Setting | Mode | Games |
|---|---|---|---|---|
| Switch on Pickup | Never, If Better, Always; W also If New, New or Better, New and Better | `cg_autoswitch`, `w_switch` | S | QW Q3 W |
| Auto Reload | Off, On | `cg_autoReload` | S | W, multiplayer |
| Weapon Keys Zoom | Off, On, Reversed | `cg_useWeapsForZoom` | A | W |
| Quick Fire | Off, On | `cl_quickweapon` | A | Q QW |
| Weapon Groups | Off, On | `cl_weapongroups` | A | Q QW |
| Show Weapon | Off, On | `r_viewmodel` | S | |
| Weapon Position | Right, Centre, Left | `r_viewmodel_center` | S | |
| Weapon Height | slider | `r_viewmodel_y` | A | |
| Weapon Sway | 0 to 200 % | `r_viewmodel_sway` | A | |
| Weapon FOV | Same, 50 to 110 | `r_viewmodel_fov` | A | |
| Hands | Off, On | `r_viewmodel_hands` | A | |

A picture of the held weapon follows these rows as they change.

**View**

| Name | Values | Setting | Mode | Games |
|---|---|---|---|---|
| Camera Movement | Off, Low, Normal | `v_motion` | S | |
| Walk Style | Game, Quake III | `v_stride` | A | not Q3 W |
| Explosion Shake | 0 to 200 % | `v_jolt` | A | |
| Screen Tint | Off, On | `v_blend` | A | |
| Own Body | Off, On | `v_body` | A C | |

**Items and players**

| Name | Values | Setting | Mode | Games |
|---|---|---|---|---|
| Simple Items | Off, On | `cg_simpleitems` | A | Q3 |
| Bright Players | 0 to 100 % | `r_fullbrightskins` | A | Q QW Q2 |
| Pick Up Items | Walk Over, Use Key | `cg_autoactivate` | S | W |
| Language | English, French, German, Italian, Spanish | `cl_language` | S | W |
| Side Page Opens Itself | Off, On | `cg_popupLimboMenu` | A | W, multiplayer |
| Difficulty | the game's words | the game's own | S | single player |

**Rules, recording and files**

| Name | Values | Setting | Mode |
|---|---|---|---|
| Ruleset | None and the game's own list | `ruleset` | S |
| Record Matches | Off, On | `match_auto_record` | S |
| Record as Spectator | Off, On | `match_auto_spectating` | A |
| Screenshots | JPG, PNG, AVIF; folder; quality | `scr_format`, `scr_folder`, `scr_quality` | A |
| Streaming | the streaming page | `stream_*` | S |
| Save Settings | On Exit, Per Game, Never | `cfg_save_auto` | A |
| Console | open it | | A |

**Menu**

| Name | Values | Setting | Mode |
|---|---|---|---|
| Menu | Modern, Original | `menu_modern` | S |
| Menu Look | the game's own, Shooter's Edge | `cr_menu` | S |
| Menu Size | 50 to 100 % | `menu_scale` | S |
| Use Free Space | Off, On | `menu_fill` | A |
| Menu Padding | 0 to 25 % | `menu_padding` | S |
| Menu Position | Centre, Top | `menu_align` | S |
| Demo Behind Menu | Off, On | `menu_attract` | A |

### 3.6 HUD

The game stands behind the page, so each change is seen at once.

| Name | Values | Setting | Mode | Games |
|---|---|---|---|---|
| HUD | Full, No Status Bar, Off | `scr_draw2d` | S | |
| Style | Classic, Modern, Arena, Tactical, Minimal, Compact | `hud_style` | S | not W |
| Size | 50 to 200 % | `hud_scale` | S | |
| Opacity | 0 to 100 % | `hud_alpha`; W `cg_hudAlpha` | S | |
| Edge Distance | slider | `hud_margin` | A | |
| Health Side | Left, Right | `hud_vitals` | A | not W |
| Weapon List | Off, Owned, All | `hud_guns`, `hud_guns_all` | A | not W |
| Move Parts | the HUD's edit mode | the layout file | A | |
| Speed | Off, On | `scr_showspeed` | A | Q QW, others new |
| Clock | Off, Time of Day, Match | `scr_clock`; W `cg_drawTimer`, off or on | S | |
| Connection | Off, If Poor, Always | `scr_netgraph` ("If Poor" new); W `cg_lagometer`, off or on | S | |
| Hit Marker | Off, Mark, Mark and Sound | `cl_hit_markers` | S | not W yet |
| Kill Feed | Off, 1 to 8 lines | `hud_fragfeed_lines`; W `cg_drawNotifyText`, off or on | S | |
| Chat Lines | Off, 1 to 8 | `scr_chathud`, `_lines`; W `cg_teamChatHeight` | S | |
| Teammates | Off, Top, Bottom; W: Off, Names, With Places | `cg_drawteamoverlay` and each game's | S | team modes |
| Player Names | Off, On | `cg_drawcrosshairnames` | S | Q3 W |
| Compass | Off, On | `cg_drawCompass` | S | W, multiplayer |
| Hints | Off, Size Pulse, Strobe, Fade, Solid | `cg_cursorHints` | S | W |
| Aim Steadiness | Off, With a Scope, Always | `cg_drawSpreadScale` | A | W |
| Glowing Items | Off, On | `cg_drawCrosshairPickups` | A | W |
| Status Bar Icons | Off, On | `cg_drawIcons` | A | Q3 W |
| Watching Help | Off, On | `cg_descriptiveText` | A | W, multiplayer |

### 3.7 Crosshair

A large preview stands at the top, over a bright and a dark background.

| Name | Values | Setting | Mode |
|---|---|---|---|
| Style | Game, ten shapes, Off; the game's own shapes after them | `r_crosshair`, `crosshair` | S C |
| Colour | Game, eight colours, Custom, By Health | `crosshair_color`; By Health: Q3 `cg_crosshairhealth`, W `cg_crosshairHealth` | S C |
| Size | 50 to 300 % | `crosshair_size` | S |
| Opacity | 0 to 100 % | `crosshair_alpha` | S C |
| Picture | your own | `crosshair_image` | A |
| Gap, Thickness, Outline | -20 to 40; 25 to 500 %; 0 to 500 % | `crosshair_gap`, `crosshair_thickness`, `crosshair_outline` | A |
| Copy / Paste Code | share a crosshair | `crosshair_code` | A |

### 3.8 Online

| Name | Values | Setting | Mode | Games |
|---|---|---|---|---|
| Max Ping | Any, 50 to 300 | `sb_maxping` | S | |
| Bandwidth | Low, Normal, High, LAN | `rate` | S | |
| Downloads | Off, Maps Only, All | `cl_allowdownload`, `allow_download_*` | S | QW Q2 Q3 W |
| Download From | Web First, Server | `cl_http` | A | |
| Show Chat | All, Team Only, Off; W has no Off | `msg_filter`; W `cg_teamChatsOnly` | S | |
| Taunts | Off, On | `cg_noTaunt`, reversed | A | W, multiplayer |
| Voice Calls | Off, Sound, Sound and Text | `cg_noVoiceChats`, `cg_noVoiceText`, reversed | S | W, multiplayer |
| Quick Chat Keys | Letters, Numbers | `cg_quickMessageAlt` | A | W, multiplayer |
| Voice From | All, Team, Friends, Nobody | `cl_voice_from` | S | |
| Mute List | names | `ignore` command | A | |
| Discord | Off, Show, Show and Join | `cl_discord` | S | |
| Hide My Name | Off, On | `cl_anonymous` | A | Q3 W |
| Prediction | Off, On | `cl_predict`; W `cg_nopredict`, reversed | A | |
| Server Pictures | Refuse, Allow | `scr_allowsnap` | A | QW |

### 3.9 At the foot of every settings page

- **Search**: type a few letters, get rows from every page. It finds our name, the setting's name and each game's old words (*gamma*, *picmip*, *always run*), in whichever game is loaded. A row whose name or setting is exactly what was typed comes first; each result has its page in the values' column, and a press opens that page on it.
- **Simple / Advanced**.
- **Reset**: this page, or everything. It asks first.
- **Configs**: Load, Save As, Share. Keys and names are kept unless asked for.

### 3.10 Tried in Wolfenstein

Tried in a level of the campaign, a row at a time. These change nothing there, so Wolfenstein's menu
leaves them out (`kUseless` in `rtcw_modern.cpp`): HUD Size, Edge Distance, Move Parts, Weapon Position,
Hands, Own Body, Screen Tint (the red of a hurt player is the game's own), Muffled Underwater (nothing
tells the sound that the eyes are under water), Download From (only Quake II's downloads read it), and
the Use key (it has its own, Activate). Weapon Height and Speed work and stand.

## 4. Remix (from the main menu)

| Name | Values | Setting | Mode |
|---|---|---|---|
| Remix | Off, On | `cr_enabled` | S |
| Weapons and Items | the game's own, or another game | `cr_items` | S |
| Monsters | same | `cr_monsters` | S |
| Players | same | `cr_player` | S |
| Movement | same | `cr_physics` | S |
| Bots | same | `cr_bots` | S |
| Sounds | same | `cr_sounds` | S |
| Announcer | same | `cr_announcer` | S |
| Awards | same | `cr_awards` | A |
| Hit Sound, Pain | same | `cr_hitsound`, `cr_hurt` | A |
| Crosshairs | same | `cr_crosshair` | A |
| Menu Look | same | `cr_menu` | S |
| Grapple, Techs | Off, On | `cr_grapple`, `cr_techs` | S |
| Mission Packs | Off, On | `cr_expansions` | A |
| Over Mods | Off, On | `cr_over_mods` | A |
| Weapon Balance | strong, weak, spacing (the five number rows) | `cr_items_strong_*`, `_weak_same`, `_pool_radius` | A |

On a server these are the server's: the rows show its values, marked *Server*.

## 5. `menu_modern`, `cr_menu`, `menu_scale`, `menu_fill`

Two questions, one setting each:

- `menu_modern` says **what is in the menu**: 1 (default) this tree; 0 the original game's pages.
- `cr_menu` says **whose look it wears**: empty the game's own; `se` Shooter's Edge's; `q1`, `q2`, `q3`, `rtcw` another game's.

| | `cr_menu ""` | `cr_menu se` | `cr_menu q2` |
|---|---|---|---|
| `menu_modern 1` | this tree in the game's look (**default**) | this tree in our look | this tree in Quake II's look |
| `menu_modern 0` | the original menu | the original pages in our look | the original pages in Quake II's look |

- `cr_menu` keeps its meaning, so nobody's config breaks.
- With `menu_modern 0` the pages are the ones from before our additions. What a player then can't reach by menu is still in the console.
- The change takes effect at once, on the page that is open.
- A mod with its own menu files keeps its menu, as today. `cr_menu se` puts ours in its place.
- Quality Classic does **not** switch `menu_modern` off: the picture is then original, the menu still finds everything.
- Stays each game's own: the scoreboard, loading screen, credits, end-of-level report, Quake III's single player tiers, and Wolfenstein's briefing, notebook and class screen.

**`menu_scale`**: 1 = the menu fills the height of the window. Quake II starts at 0.65, since its plates are the largest and touch at 1; `menu_modern 0` is always full size. 0.5 = half as large, as a menu on a 640x480 screen in old Quake. **`menu_fill 1`** (default): the freed space is used, so more rows fit and long values get room. At size 1 it changes nothing.

**A page takes only the room its rows need** (`menu/page_room.hpp`), so a short page stays one block: title, rows and the line about the row together. **`menu_align`** stands that block in the middle of the window (0) or at its top (1). **`menu_padding`** (0.05: 5 % of the window's height) is kept free at the edges, by a long page and by one at the top. Both do nothing at size 1. The server list and the demos pages follow `menu_scale` and use the whole window, so these two leave them alone.

| Game | `menu_scale` | `menu_fill` | Why |
|---|---|---|---|
| Quake, QuakeWorld | yes, in whole pixels | yes | the letters are pixel art; other steps blur them |
| Quake II | yes, in whole pixels | yes | its own `ui_scale` (1 to 10: that many pixels to one of the game's) wins while it is set |
| Quake III | yes | yes, on every page of rows | the main menu, the player's page, the tiers and hosting are pictures laid out for one size |
| Wolfenstein | yes | yes, on every page of rows | its backdrop and flaming name keep the whole screen; under the name the title, the window and the foot are one block, which grows taller for more rows, never wider. The main menu's words stay on their line at the foot |
| Shooter's Edge look | yes | yes | |

### Where it lives

| What | Where |
|---|---|
| The shared rows, a table a page: name, setting, values, hint, advanced | `games/shooters_edge/menu/modern/*_pages.cpp`, spelled with `modern_rows.hpp` |
| Put together for one game: pages, rows, keys, the foot, search, reset | `games/shooters_edge/menu/modern/modern_menu.cpp` (`ModernMenu::build`) |
| A game's part: its own rows and keys, shared rows and keys it does without (`page/id`, `keys/+use`), pages of its own it keeps | `games/<id>/menu/<id>_modern.cpp`, handed in as `MenuTable::modern` (`modern/modern_parts.hpp`) |
| What a search finds a row by: its name, values and line; every setting it writes and a key's command (`build_menu`); the loaded game's synonyms (`ModernMenu::name_rows`); the other games' names; its plain words | the last two by hand: `menu/modern/old_names.cpp`, a line a setting, and `also(row, "words")` on the row |
| How a page looks | the game's look, as for its original menu: `menu/classic_view.cpp` (Quake), `q2_menu_look.cpp`, `q3_look.cpp` |

A row whose setting or command the running program lacks is left out, so one table serves a game
alone, a mod, and all of them together. A row over several settings (`pairs`) writes and reads them
as one. A value none of the choices has reads *Custom*, or as it is where any value is fine (`offer`).

Left out because nothing answers them yet: a key for the next player to watch, and a page for calling
votes. Render Scale offers 25, 50 and 100 %, the steps that stay sharp.

### How Quality maps to the levels of `r_quality`

Classic 0, Low 2, Medium 4, High 6, Very High 9, Ultra 10. Very High is the level the game ships at
(`kQualityShipped`), so a fresh install reads Very High. The levels between stay for the console and
read *Custom* in the menu. Low and Medium draw the picture at half size, High and up at full size.

## 6. What moves where

| Today | Then |
|---|---|
| Quake: Options, one long page | Video, Audio, Controls, Game |
| Quake: Video Options (HUD rows) | HUD, Crosshair |
| Quake: Setup under Multiplayer | Settings, Player |
| Quake: Screenshots, Streaming | Settings, Game |
| Quake II: Game | Single Player |
| Quake II: Options and More Options | Audio, Controls, Crosshair, HUD |
| Quake II: Video and More Video | Video and Graphics |
| Quake II: Player Setup, downloads | Player; Online |
| Quake II: Address Book | Join, Favourites |
| Quake III: Setup | Settings |
| Quake III: System (Graphics, Display, Sound, Network) | Video, Audio, Online |
| Quake III: Game Options | Game, HUD, Crosshair |
| Quake III: Cinematics | Demos, Films |
| Quake III: Team Arena, Mods | Change Game |
| Wolfenstein: name, pick up, reload, chat of own side | Player, Game, Game, Online |
| All: Classic Remix | main menu, Remix |
| All: Server Settings | ESCAPE, Server |
| All: Held Weapon | Game, Weapon |
| All: Ruleset | Game |

## 7. Rows that go

They leave the modern menu. Those marked * keep working in the console.

| Row | Games | Why |
|---|---|---|
| Lookspring*, Lookstrafe*, Free Look* | Q QW Q2 Q3 | from before mouse look was normal |
| Screen Size* (the frame round the picture) | Q QW Q2 Q3 | made for slow computers; Render Scale and HUD replace it |
| Sound Quality, Sound Compatibility | Q2, W (quality) | for 1997 sound cards |
| Connect Speed by modem | Q2 Q3 | becomes Bandwidth in four words |
| Sync Every Frame* | Q3 W | Low Latency does it better |
| Hardware Gamma* | Q2 | Brightness works without it |
| Texture Intensity* | Q2 | Brightness does it |
| Texture Quality / Detail* (`r_picmip`) | Q2 Q3 W | made for cards with a few megabytes of memory |
| High Quality Sky, Dynamic Lights, Marks, Brass | Q3 W | Sky, Lighting, Bullet Hits and Shells |
| Ejecting shells and blob shadows as own rows | Q2 Q3 | same |
| HUD Panels, HUD on Left Side, Old Status Bar | Q QW | the Style row and Move Parts |
| Joystick | Q2 | returns as a page of its own when gamepads work |
| Glass While Unseen, Reloading, Muzzle Fire under Held Weapon | all | Reloading is on where the weapon has it; the others are in Effects |
| Match Monsters, Player Collision (Remix) | all | follow Monsters and Movement |
| Go to Console as a main row | Q Q2 | the key does it; one Advanced row stays |

## 8. What Counter-Strike 2 has and we lack (part e, built after the tree)

| Feature | Home | Row |
|---|---|---|
| Search in settings | engine menu | M187 |
| Pick a resolution, refresh rate and aspect ratio from lists | engine window | M188 |
| Hold or toggle for crouch, walk and zoom | shooter module | M189 |
| Crosshair gap, thickness, outline, and a code to share it | engine HUD | M190 |
| Microphone choice and a test of your own voice | engine sound and voice (`platform/microphone.hpp`, `ui/mic_rows.hpp`) | M191 |
| Mute everyone, the enemy team, or all but friends | shooter module | M192 |
| Brightness page with a test picture | engine menu (`ui/brightness.hpp`) | M193 |
| Connection warning only when it is poor | engine HUD | built but for W's row (M194) |
| Hit marker in every game | shooter module | M195, off under rulesets that forbid it |
| Sound profile (Natural, Crisp, Smooth) | engine sound | later |
| Music volume by moment (menu, match, last minute) | classic layer | later |
| Extra buffering for bad connections | engine network | later |
| Number keys pick whom to watch | shooter module | later |
| Show HUD colour choice | engine HUD | later |

Not taken: player contrast boost (our Bright Players does it, and rulesets forbid it), item inspection and buy-menu rows, left/right ear isolation.

## 9. Sources for Counter-Strike 2

- https://steamcommunity.com/sharedfiles/filedetails/?id=3046217806
- https://prosettings.net/guides/cs2-options/
- https://www.fpshub.com/1107929/counter-strike-2-update-for-09-22-2026/

These are player guides, not the game itself, so single names may have changed since.
