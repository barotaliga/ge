# The classic layer: what cost a round, by subject

Folded from the skill's lessons on 2026-12-27. Read the section you are about to work in.

## A weapon of one game in another's hand

- **The clock.** A hand that must stand one frame ready before it fires again shoots every N + 1
  frames for a run of N. Measure the time between two shots in a test. A rule that changes a clock
  must reach the player's own prediction; a client that has not agreed to it is told to predict nothing.
- **The path, not only the harm.** A missile's kind (thrown in an arc, or straight) defaults
  silently: check kind and speed as it leaves, and fire at two distances.
- **A lent row (`LentArm`) is the trigger held**: one refire, one spread, taken where the gun settles.
  Check it against the lender's gun-range lab, whose figure is a standard deviation (a square spread
  of half-width `s` reads `s / sqrt(3)`). A number the row takes from the module becomes one named
  constant both use.
- **A game of a higher licence tier lends by a record** (`LentThings`, a pointer in `GameModule`), since
  shared files may not include its `defs/`. Where a thing goes is settled by name in a shared table; a
  name nobody lends leaves the played game's own. Prove the shared half on `labs/lent_sample.hpp`.
- **A setting one server binds as a cvar and another lists as a rule** keeps its help in one constant,
  and is told on the wire only when set, or old recordings change.
- **Names and pictures for the bar go by the thing's MODEL**, never by pair of games. Ask for the
  picture first and keep the played game's when it does not read. Once names change, look things up
  by number, never by name. A nearly black icon has a lit twin (`_select` before the ending).
- **A crosshair maps default to default**: the default's number is not 1 in every game.

## Third-generation models worn elsewhere

- A `.md3` held weapon is never read alone: `held_parts` joins weapon, hands and barrel at the eye.
- A surface's material name is often a script's, not a picture: resolve it through ITS game's book
  (`rtcw_worn_materials`, `MaterialRules::rtcw_single`). Grey or white parts mean the wrong rules or book.
- A model built by hand fills `source_vertex`, or its normals read past the end. Each frame is its own
  `Frame::group` unless frames loop by time, or the window draws the first pose for ever.
- A head's own skin file (`head_<skin>.skin`) names the head's model; parts of one picture share one
  band of the atlas. A missing model's placeholder takes a one-pixel skin.
- A changed copy of a model played on the GPU needs its own `g3::model_look`.
- Film a lent figure running, firing and dying; a still hides a stuck pose.
- A figure that has only stood keeps its torso level; one that landed tips it. Stage the history as
  well as the pose before comparing.

## Drawing one game's things under another's rules

- A game draws its own lent things (`FxModule::lends`, `lend_things`), hands and bursts
  (`FxFrame::lent_hits`); never copy its turn, bob or look into the shared drawer. A picture lab sets
  `FxState::lent` and calls `lend_hand`, or shows the played game's.
- Draw from `RemixFiles::files`; the lent thing is in the other packs. Lend rows BEFORE the campaign's
  program is made.
- A speck's number names a shade in ITS game's palette (`first_shades`, `second_shades`).
- A 46 map in the classic look is drawn whole by its materials (`draw_world` leaves early): shared
  effects' births, models and lights are stepped and never seen; another game's go in as meshes.
- On a version 29 map `BrushTracer` meets nothing and `Surface::normal` is zero: trace the leaves
  (`RtcwTracer`), take the normal off the first triangle.
- A thing drawn by a path of its own is pushed to that game's shadow casters too.
- Keep nothing that points into `ThingsRead` past the read; ask `ThingsFrame::map` on a frame.
- A module's GPU code sits in its own file behind its `FxModule` row, listed in
  `se_client_gpu_sources`, or it pulls the GPU into the headless client. Every material a thing uses
  joins the scene at the read; room for the most a frame can hold is made once.

## Maps and scripts of a guest game

- Load a remixed map with `load_remixed_map` and the played game's OWN files; `load_named_map` over
  the joined files leaves `from_game` empty and reads its scripts by the wrong rules.
- A guest's scripts only ADD names the played game lacks (`MaterialBook::fill_in`); what is WORN is
  read by its own game's book first.
- Host a guest map from the WINDOW once: a game with two programs picks one by the map's name.
- Draw the same eye with the setting off and compare: the map itself may have changed.
- Look at a game's textures before naming their stuff (`woodflr` is flagstone): sum face area by
  name over every map and look at the first fifty.

## Stand-ins and campaigns

- A stand-in monster is settled by the levels that hold most of what it replaces: run the campaign
  player over them (`rtcw-play --map= --monsters=`) and watch the count of loads, at the hardest
  skill too. A trait of the replaced one (getting up again) must not pass to its guest.
- A bot that stands still at a door: print the door's state before touching the plan. A name shared
  by a team's parts belongs to its leader.

## Shared code held to a game's own

- Compile the game's shared code unchanged into a module, run it in `kits/quakec/qvm.hpp` with traps
  answered by OUR world and libm, and step both line by line. What cannot compile alone goes in as
  copied arithmetic, our side split into steps with no entity in them. Count outcomes in the
  recording before trusting a clean run; break ours once on purpose.
- A module has 32-bit floats only: write in float in the written order (`ceil(100 * 0.66f)` is 66).
- A hash that differs with every printed field equal is found by stepping both on copies of the
  same inputs and printing the byte offsets that differ. Snapshot the dice first.

## Files, servers and settings

- State a player sets on a search path is a `std::shared_ptr` moved across in `open_game_dir`. A rewrite
  of every read belongs in `find_file`, behind an "is empty" check.
- A server's config runs BEFORE the first frame: starting a clock there must not reset the list.
- A newer protocol's form is `Channel` fields whose defaults are the old form.
- A file list's models are loaded with the model list (`ModelLoad`), never in the frame.
- A board outside the game (the hub) runs the game's own board code (`GameAdapter::hub_board`).
- `cr_crosshair` and its like are saved in the test's config: name them on every start.
- `r_quality` sets `r_living`: write `r_quality 2; r_living 0` in that order. `r_living 0` makes a debug
  build's pictures take seconds instead of minutes.
- Quake II's demo keeps `players/` beside its pack: unpack both before a picture of a figure.
- `noclip` holds Quake III Arena's weapon; `weapon N` straight after `give all` is refused: wait a second.
