# Shooter's Edge content

Shooter's Edge has no game of its own: it is the menu and the moon backdrop, and it loads the classic
games the player owns (Quake, QuakeWorld, Quake II) and remixes them. All here but `players/` and `models/`
(figures and weapons a player may pick for a classic game) exists only for the BUILT-IN ARENA, the free match the headless tests and labs run because the classic packs are never
committed; no player starts it, and a classic game always plays and shows its own content. Read
`.agents/skills/free-assets/SKILL.md` before changing anything here, and
`.agents/skills/original-assets/SKILL.md` before making anything new: a figure for a classic game, or
content for Shooter's Edge's base game when that starts.

| File | What |
| --- | --- |
| `sounds.tsv`, `models.tsv` | The registry: every sound the arena plays and the held weapons its labs draw, by our name, with what plays or shows it |
| `classic.assetmap` | The classic sound names (and the numbered sound sets maps pick) mapped to ours, so the arena's mod is heard |
| `sounds/`, `models/view/` | The files: mono 16-bit 22 050 Hz WAV; the held weapons built in Blender (`ge asset build`) |
| `models/items/` | The same weapons as they lie on the floor and are carried by others, and the boxes of ammunition (`r_weapon_models forge`), built to `models/SPEC.md` in the style of `models/STYLE.md` |
| `players/` | Player figures of our own for the classic games (`r_player_model`), built in Blender to `players/SPEC.md` |
| `models/vitals/` | Armour and health of our own for every classic game (`r_item_models vitals`), built in Blender to its `SPEC.md` |
| `kit/` | What those builders share: shapes from distance fields, meshing, charts, light baked in, the palette, small PNGs |
| `maps/` | The arena's plans (`secli map build`), the labs' maps |
| `CREDITS.md` | Where each file came from, who made it and its licence |
