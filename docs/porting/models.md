# Models: figures, skins, poses, items, the weapons players carry

Everything in a level that is not the map: players and monsters, their skins and colours, their
frames and poses, the items and weapons lying about, missiles, gibs, flames, and the weapon each
player carries in the third person. The held weapon in the first person is its own page
([`held-weapons.md`](held-weapons.md)).

## Shared

| Layer | File | What it gives |
| --- | --- | --- |
| Engine | `engine/render/morph.hpp` | THE MORPH PASS: vertex-animated meshes, two frames blended on the GPU, tints, holes (`kMarkHole`), warps (`MorphWarp`) |
| Engine | `engine/render/sprites.hpp`, `sprite_shapes.hpp` | Sprites and their facing |
| Engine | `engine/assets/` (`gltf.hpp`, `iqm.hpp`, `pcx.hpp`, `tga.hpp`, `image.hpp`) | Authored models and skins; the picture formats a skin comes in |
| Engine | `engine/overview/mesh_picture.hpp` | A mesh drawn small on the CPU, as a figure or an icon (the live map) |
| Morph plugin | `kits/morph/read.hpp`, `model.hpp` | EVERY classic model family (the first's, the second's, the third's) and the sprite families into ONE form: skins, the seam split, every frame a morph target; damage refused |
| Morph plugin | `kits/morph/tags.hpp`, `skin_file.hpp`, `blend.hpp` | The third family's own: a tag between two frames and what hangs on it, skin files (a material a surface), a frame blended on the CPU with its packed directions, a frame's reach and the level of detail by size in the view |
| Morph plugin | `kits/morph/skeletal.hpp` | A skeletal model posed through its clips into morph frames, so the morph pass draws it unchanged |
| Morph plugin | `kits/morph/smooth.hpp` | Per-frame smooth normals (`r_models_smooth`) |
| Morph plugin | `kits/morph/carry.hpp` | A figure's pieces cut out by shared edges, a piece's rigid fit across frames, a held model placed per frame (`carried`, `carried_by`), a mesh's geodesic ends (`surface_distance`, `surface_ends`: hands, feet, head) |
| Morph plugin | `kits/morph/glb.hpp`, `overview_mesh.hpp` | A model as glTF (classic enhance's models stage); one frame for the overview |
| Brush plugin | `kits/bsp/app/grid_light.hpp`, `material_scene.hpp` (`add_entity_material`, `PlacedMesh`) | A 46 map's light grid read at a place, the frame's lights that move added, and laid on a mesh's vertices; a mesh that is not the map drawn by the classic picture with a material of its own |
| Classic plugin | `games/shooters_edge/games/q3/defs/q3_figure.hpp`, `content/q3_figure_files.hpp`, `client/q3_model_meshes.hpp` (over `kits/gen3/app/model_meshes.hpp`) | Quake III's figure: the animation table, legs and torso on their own clocks, the swing behind the view, the three parts' places; its files with coarser levels and skin files, the default figure; models and figures as meshes of a frame at quality 0 (lit by the grid and the lights that move, drawn in the fog volume they stand in, a level of detail each view) |
| Game module | `games/shooters_edge/games/q3/client/q3_things.hpp` | Quake III's frame scene in the classic picture: a figure with its held weapon, barrel spin, muzzle flash and a power's shell; items on the frame's clock; shots along their flight; the lights they cast. Made at the world's read through `client/world/world_things.hpp`, the seam any game module's things in a map drawn by its materials go through |
| Game module | `games/shooters_edge/games/q3/client/q3_effect_meshes.hpp`, `q3_thing_read.hpp` | Quake III's effects in the classic picture as meshes of the frame: a burst's ball of fire or model, blood, a rail's strip, a bolt's four strips cut at the world with its crackle, the teleport's flash, a pellet's burst kept for its life, smoke behind a missile; pictures and strips turned to each view's eye. What both drawers read at the world's read the same way (a model with its materials, a frame's room for it) |
| Brush plugin | `kits/bsp/mark_cut.hpp` | A square mark cut out of the world's surfaces it lies on (any family): the triangles its box reaches trimmed in the square's own frame, pieces with the picture's coordinates; which faces take it by how squarely they face it, a game's bare flags and contents, the limits |
| Game module | `games/shooters_edge/games/q3/client/q3_marks.hpp` | Quake III's wall marks and figures' shadows in the classic picture: a burst's mark stamped once and kept ten seconds, its colour by age (the plasma's glow and cooling), 256 pieces with the oldest making way; a shadow under each figure cut anew each frame, darker the nearer the floor; a stain of blood kept the same way |
| Game module | `games/shooters_edge/games/q3/client/q3_gibs.hpp` | A body burst apart in Quake III: ten pieces thrown by a seed, each one's fall in legs of free fall through the map's brushes (the bounce that keeps six tenths, the rest on a floor, the pit that takes it), when it drips and how it sinks at its end; no drawing |
| Game module | `games/shooters_edge/games/q3/client/q3_plum.hpp` | The score that rises over a kill in Quake III: where each digit's picture stands for an eye through its four seconds (the rise, the swing, the row), its colour by the score; no drawing |
| Classic plugin | `games/shooters_edge/classic/vweps.hpp` | Visible weapons: the list line, model paths, the fixed list, finding gun, axe and hands, stand-ins built in memory from the player's pack |
| Classic enhance | `games/shooters_edge/enhance/models.hpp`, `cached.hpp` | The pack's models as glTF with enhanced skins, sprites as PNGs; read back by name |
| Shell | `games/shooters_edge/app/classic_models.hpp`, `figure_frames.hpp` | Models, sprites and brush items as morph meshes; one figure's frames mapped to another's by their names' kinds |
| Shell | `games/shooters_edge/client/world/world_models.hpp`, `model_lerp.hpp`, `model_filters.hpp` | Loaded, placed and drawn each frame (`filtered_models` swaps carried weapons); drawn between frames; gibs, bodies and flames hidden by choice |
| Shell | `games/shooters_edge/games/q1/net/qw_looks.hpp` | The skins and figures a server offers (`listskins`) |

## Each game's

| | Quake | Quake II | Quake III Arena | Later: the sector family |
| --- | --- | --- | --- | --- |
| Model family | its own, one skin a model, shirt and pants colours | its own, `.pcx` skins in a folder a player model | its own: a body of head, upper and lower parts joined at tags, `.skin` files, coarser levels by distance; drawn in parts at quality 0 | sprites in eight rotations; 3D models remixed in stay models at first; baking them to sprites stays open as a setting (`docs/porting-cross-remix.md` § A model drawn as sprites) |
| Poses | the frames' names (`classic/figure_frames.hpp`) | `games/q2/server/q2_poses.hpp`, stepped at 10 Hz and eased | its animation table (`q3_figure.hpp`): legs and torso apart | sprite frames by state |
| Carried weapon | none in its model: built by `carry.hpp` from the player's pack | a weapon model a figure, the swap only | its weapon models at the hand's tag | a sprite of its own |
| Gibs | its rules' gib models | `games/q2/server/q2_gibs.hpp` | its own (`games/q3/client/q3_gibs.hpp`) | its own |

## Adding a game

1. The model family's reader into `kits/morph`'s form, fixture writer and fuzz case. A family
   whose parts join at tags (the third's) is drawn in parts at quality 0, as its game drew it
   (each part blended, lit and placed on the CPU), and joined into one form for the morph pass.
2. `open_model` in the game's adapter; skins through the shared calls, so stand-in PNGs and the
   enhanced cache work at once.
3. Its poses by the frames' NAMES (`figure_frames.hpp`), so remix plays another game's figure.
4. Its server's model list and weapon index for carried weapons; the swap is shared.
5. Every classic-enhance stage on its models (`models.hpp`), counted against the packs.
6. **How its figures die** (`v_ragdoll`, `docs/ragdoll.md`): the marks of each figure
   (`ClientModule::corpse_marks`), the pieces that bleed (`bleeding_piece`), what a body sounds like
   as it lands (`FxModule::body_sounds`), whether its rules tear their own dead (`gibs_its_dead`), and
   **the deaths that still act** (`dying_acts`): a last shot or a stagger is drawn as the game
   animates it, and only then does the body fall. A game's dying soldier who shot from the floor
   as a limp body was the bug that made the list; look for scripted deaths in every monster.
7. Its items at home and lent: how each lies, turns, bobs and glows (`item_turns`, `item_glows`), read
   by one function wherever the item is drawn, so another game that borrows it sees it move as its own
   game does.
8. Its gibs, filters and statics; the live map's icon for each of its items (`livemap/icons.hpp`).
   Its players show there with nothing done here (a little person in his side's colour,
   `livemap/pawn.hpp`) until the map can draw their model ([demos](demos.md) step 7).
9. **Faces that act and limbs that bend, for films** (M230; § Figures that can act): the marks of every
   player figure and of every monster with a face.

## Figures that can act

A film made in a game (`docs/movies.md`) says `smiles`, `winks left`, `looks surprised`, `bends left elbow 60`. A
game whose figures are MODELS gives them that as part of its port, or no film of it has a close-up. It needs no
animation of the game's own and no new model: the engine cuts the painted face fine and bends it
(`engine/face`), and bends the limbs by the skeleton its dead fall with (`engine/ragdoll/posture.hpp`).

1. **Who.** Every player figure first, then each monster with two eyes and a mouth. A closed helmet or a visor has no
   face: leave it without marks, and the film says so by name. Write down who was left out and why.
2. **The face's marks**, one line of text a figure (`engine/face/marks.hpp`), kept in the game's
   `client/<id>_front_faces.cpp`. Read them off a picture of the head from straight in front, in a frame you name and
   in the file's own units, never off the skin's texture: his left eye, his right eye, the mouth's two corners, the
   chin. What covers a mark takes it (a cigar, a visor's rim): put it on the skin beside it. `shut` is a mouth that
   must not open.
3. **Look at it before any of it is wired**: `labs face --model=<figure.glb> --marks=<file> --name=<figure>` draws
   every expression on it, and `--do="left lid"` one alone. Most faces take two or three rounds of moved numbers. The
   model comes from the player's own files and is never committed.
4. **The limbs** ask for nothing more once step 6 of the list above is done: they use the same marks as the limp body
   (`ClientModule::corpse_marks`). See that what the hand holds goes with the bent hand.
5. **Hand them in**: `ClientModule::front_face` gives a model file's `FrontFace` (the model, the frame, the line).
   Figures the vertex models' pass draws need nothing more. One made of several models marks the head's file alone,
   and sets `FilmFigure::face`, draws `FilmBody::moved` and takes a recording's players by `FilmCast::moved` (the
   pattern is Quake III's, `games/q3/client/q3_moved.hpp`). Add the game's file to `every_games_marks_read` in
   `tests/shooters_edge_moved_face_test.cpp`.
   What shows inside a face (eyes, teeth, lashes) is drawn with `inside_mesh()` and `inside_picture()` of
   `client/figures/moved_face.hpp`: one mesh and one picture serve every face. Keep the picture's sides powers of
   two where the game's renderer rescales any other.
6. **Done when** a staged scene, close up (`movie_sheet`; `tilt` the camera for a tall figure), shows each of these on
   one player and one monster: a smile, anger, surprise, a wink, a glance to each side, a spoken line, a bent elbow.
   HIS left is the left: check the wink and the elbow, as `winks left` shuts the eye on the picture's right. Look at
   every marked face, as no test sees a wrong one, and run `movie_trace` on the film. Nothing of it runs outside a
   film.

**A game of sprites is left out, on purpose.** Its figures are pictures painted from a few sides: there is no
surface to slide the paint over, and each frame and each side would need marks and a hand-drawn change of its
own. Its films still have its figures: they walk, shoot, speak in subtitles and voices, and die in the frames they
have. Hand in no marks, and the film's words for faces and limbs name the figure as one that cannot. Another
game's 3D figure cast in its maps keeps its face.

## Brought and left behind

| Benefit, now every game's | From | Layer |
| --- | --- | --- |
| Weapons seen in other players' hands | Quake II and Quake's community | `carry.hpp` (shared), `vweps.hpp`; Quake's figure gets one cut and fitted from its own pack |
| Animation blended between frames | the later clients | `model_lerp.hpp`, the morph pass |
| Gib, body and flame filters | Quake's community | `model_filters.hpp`, both games |
| Upscaled skins, smooth normals | ours | `r_models_upscale`, `r_models_smooth` |

| Drawback left behind | How |
| --- | --- |
| Figures stepping at the server's 10 Hz | eased in the window, blended between frames |
| A missing model file drawn as nothing or an error | stand-ins built in memory from the player's pack, never written to disk |
| Facetted low-poly figures | optional smooth normals, creases kept |

## Gaps

- The sector family's sprites in the morph pass.

## Labs and tests

`morph`, `morph-joined`, `q3-look` (`--figure`), `gpu-morph`, `se-models`, `se-q2-models`,
`se-deaths`, `se-vweps`, `se-vweps-fit`; `tests/morph_*_test.cpp`.

## Lessons (from the carried weapons)

1. Hands are the surface ends nearest the gun, measured ALONG the surface from the body's middle;
   straight-line distance misses the far hand.
2. The second hand is more than two hand-reaches from the first along the surface.
3. A grip is a piece hanging under the weapon, taller than long; the rear grip goes in the rear hand.
4. Measure the underside along triangle edges.
5. Aim the weapon along the figure's own gun, not along the line between the hands (that line ran
   15° further out and tipped some weapons up); tip it up only as far as keeps its underside on
   the front hand.
6. Fall back to the gun's motion in deaths.
7. Draw the figure alone with its hands coloured before tuning anything.
- Another game's figure plays this game's poses by its frames' names, and wears its own palette.
