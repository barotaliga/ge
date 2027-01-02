# Input devices

How a player's hands reach a game: keyboards, mice, gamepads, joysticks and HOTAS, steering
wheels with pedals and shifters, touch screens, and what the game tells them back (rumble,
lights, force feedback). This page is the design. The procedures are the `input` skill's, and
the milestone rows are [`goals.md`](goals.md) M19a–M19e.

The engine is genre-agnostic, so input is too. A skiing game needs keys that ramp like a hand
and a pad's sticks. A first-person game needs raw mouse deltas, every key bindable and a
console's text. A racing game needs a wheel's lock, three pedals, a shifter and a motor that
pushes back. A flight game needs a stick, a twist, a throttle and its hat. All of these go
through one layer, and a game only names the ACTIONS it wants.

## The layers

```
games/<game>                its actions (ActionDef) and its default bindings file
        │
engine/play/devices         a person's actions become the play contract's axes, per step
        │
engine/input                the device model, events, the state, shapes, actions and contexts,
        │                   rebinding, the device database, touch controls, players, feedback,
        │                   the event log, the simulated backend. No platform: pure C++
        ▲
backends                    feed it events and play its feedback:
  engine/platform (SDL3)    keyboards, raw mice, gamepads, joysticks, wheels, haptics, touch,
                            on macOS, Linux and Windows (M19b; the phones with M11):
                            platform/devices.hpp
  engine/input/sim          simulated devices on a virtual clock: tests and labs (M19a)
  an event log              a recorded session played back (M19a)
  Steam Input               the store's controller layer (engine/services/controllers.hpp, M20e):
                            the store reads the pad and hands actions, merged with the rest
```

`engine/input` (`ge_input`, namespace `ge::input`) depends on `engine/core` alone. A backend is
anything that writes a frame's events into a `Queue`. The platform's backend is the only code
that includes SDL; the simulated one runs anywhere, which is why every test and lab of this
layer runs in the GPU-less Linux container with no device plugged in.

## The model

| Piece | File | What |
| --- | --- | --- |
| Device | `device.hpp` | `DeviceInfo`: its kind (keyboard, mouse, gamepad, joystick, wheel, flight stick, throttle, pedals, touch), its family (how its face buttons are labelled), USB ids, a stable model key, counts and `Feature` bits (rumble, trigger rumble, light, player lights, gyro, accelerometer, touchpad, force, battery, raw motion). A gamepad's controls are POSITIONAL (`south`, `left_x`), so one binding works on every pad |
| Event | `event.hpp` | One 32-byte POD for everything a device does: keys (HID usages), text, raw mouse motion, buttons, the wheel, pad and joystick buttons and axes, hats, the gyro and accelerometer, fingers on a screen or a pad's touchpad, the battery, plug and unplug |
| State | `state.hpp` | A frame's events folded into held, pressed and released per device. A tap shorter than a frame is pressed and released in that frame. Keys are pooled into one keyboard, motion into one mouse (summed in doubles, so a high-rate mouse loses nothing); every other device has a slot. The last used device is tracked for prompts |
| Names | `names.hpp` | Every key, button, axis, kind and event type spelled both ways; `pad_label` says what each family prints on a button (south is "A", "cross" or "B") |
| Shapes | `shape.hpp` | Dead zones (axial, radial, scaled radial, sloped), the outer edge, a response curve, the anti-dead zone, thresholds with hysteresis, and the key ramp (a held key eased toward full like a hand) |
| Actions | `actions.hpp` | A game's actions (button, axis, stick, delta), bound in CONTEXTS to sources; `evaluate` reads the state through them once a frame |
| Bindings file | `bindings_text.hpp` | The map as text: what a player's rebinding saves and what a game ships as its defaults |
| Rebinding | `rebind.hpp` | Capture the next deliberate input as a source; name its conflicts; put it on an action |
| Device database | `device_db.hpp` | What a wheel's, pedals', stick's or throttle's raw axes MEAN: roles (steer, throttle, brake, clutch, handbrake, rudder, toe brakes, twist, slider, the thumb stick) with their ranges, and the buttons that are gears and paddles; learned by moving each control |
| Touch controls | `touch.hpp` | Zones of the screen as floating or fixed sticks, buttons, levers and drags, read by bindings as `touch:<name>` |
| Players | `players.hpp` | Which device is whose: join on press, a keyboard brings its mouse, an unplugged device leaves its player waiting and comes back to him |
| Feedback | `feedback.hpp` | Rumble, trigger rumble, light, player lights and force-feedback effects (constant, ramp, the periodic waves, spring, damper, friction, inertia, with envelopes), as a desired state per device |
| Event log | `event_log.hpp` | A session's device events as text, frame by frame: recorded and replayed to the same state |
| Simulated backend | `sim.hpp` | Devices in code on a virtual clock, and a simulated wheel rim that the feedback turns |

## Actions, not keys

A game states its actions once in code and never reads a key:

| Kind | Value | Typical sources |
| --- | --- | --- |
| `button` | held, pressed, released | a key, a pad button, a trigger past its threshold, a touch button, a wheel's paddle |
| `axis` | -1 .. 1, or 0 .. 1 for a lever | a stick's axis through its shape, a trigger, a pedal's role, two keys ramped |
| `stick` | two values in the unit disc | a pad's stick through its stick shape, four keys, a touch stick |
| `delta` | two unbounded values a frame | the raw mouse, the gyro (rad/s over the frame), a stick or a key at a rate, a touch drag |

**Every source of an action is read, all the time.** Buttons are OR'd. On an axis or a stick the
keys' pushes are summed (left and right held together cancel) and ramped, the strongest analog
source wins, and between the two the larger push wins. Deltas add. So a keyboard and a pad
steer together with no switch, the way a player expects.

**Contexts** bundle bindings a game turns on and off (`ride`, `menu`, `console`). A `blocking`
context takes the sources it binds from those after it: while the console is open, a typed `a`
does not steer. **Chords** read a binding only while another source is held (`with=key:left_shift`).

**Per player**, `evaluate` reads only the devices `players.hpp` gives him; with one player
every device is his.

### The bindings file

```
ge-bindings 1
context ride
bind steer key:a value=-1 ramp=6,9
bind steer key:d ramp=6,9
bind steer pad:left_x deadzone=0.12,0.97
bind steer role:steer
bind tuck pad:right_trigger
context play
bind look mouse:x value=0.022
bind look pad:right_stick zone=scaled_radial curve=1.6 rate=180
bind look gyro:y value=-57.29578
bind fire mouse:left
bind fire pad:right_trigger threshold=0.3,0.2
bind sprint key:w with=key:left_shift
context drive
bind clutch role:clutch
bind shift_up role:shift_up
bind shift_up joy:button4 device=046d:c24f
```

A source is one word: `key:<name>`, `mouse:left|…|x|y|wheel_y`, `pad:<button>|<axis>|left_stick`,
`joy:button<N>|axis<N>|hat<N>_up`, `gyro:x|y|z`, `touch:<control>` or `role:<role>`. A trailing
`+` or `-` reads one half of an axis. A mistake names its line and what to write instead.

## Raw mouse, for a first-person game

A first-person look needs the device's own counts: no pointer acceleration, sub-pixel, every
report. The event carries the delta as the device gave it (`aux = 1`: raw), the state sums a
frame's deltas in doubles, and a `delta` action scales them (a sensitivity in degrees per
count). The backend asks for relative mode when the game captures the pointer (M19b, SDL3's
relative mouse mode, which reads raw input on Windows and Linux). On macOS the window's
relative motion carries the system's pointer acceleration whatever the hints say, so there the
counts come from the GameController framework's mice instead (`platform/raw_mouse.hpp`: each
mouse's moved handler adds to one feed, and the pump turns a frame's sum into one motion event
while the window is relative and raw is wanted; until the feed has delivered once, the window's
motion stays, so the mouse never goes dead). Because each event is
stamped with its time on the backend's clock, a game that wants mouse input sampled at its own
rate (a usercmd per server tick) can split the frame's events by time; the log keeps the stamps.

On a Mac a program beside the game can hold every press, and the movement behind it, on its way to the
window (a window snapper's event tap: 35 to 42 ms a click measured). `held_presses.hpp` tells that
from the game's own long pictures, and the controls deck says it once in the console.

**Who has the mouse** (`input/mouse_capture.hpp`): the look takes the pointer the moment its
window gets the focus (a click on the window or on the app's icon in the Dock or the taskbar, an
alt-tab back), with no second click in the window, and gives it back only for what the game's
`Release` bits name: the console, a menu, a demo's play bar. `follow_capture` is a pure function
of the frame's facts (focused, console, menu, watching) that answers take, let go or nothing, and
the backend acts on it. A lost focus always lets it go. While it is held, a menu that stays up
reads the keys only, since a held pointer is frozen where it was. Shooter's Edge keeps the bits
in `m_release` (default 7: the console, a menu and the play bar; 5 keeps it through a menu,
which the keys then drive).

## The pointer's picture (M151)

A game may give the system's own mouse pointer a picture of its style: `ui::make_pointer`
(`engine/ui/pointer.hpp`) makes it of a small one, and `platform::set_pointer_picture`
(`engine/platform/window.hpp`) shows it over the window or gives the arrow back. The system moves
it, so it never lags at any frame rate, and it is over every page without the page knowing; a
picture drawn by the frame would lag and be missing wherever a page forgot it.

- **The art** (`PointerArt`): the picture, the columns kept in each row (several spans to a row;
  none: what its alpha shows), the lean in degrees, the brightness, the longest side in px and
  the rim's width and colour. The hot spot is the made picture's corner nearest the top left
  unless `tip` names a place in the picture.
- **Sharp on any screen**: the small picture's pixels stay squares of whole colour however far
  they are turned, and the pointer is drawn anew for each screen scale from 100% to 300%, so
  Windows and macOS take the one that fits and X11, which takes one, is given the nearest.
- **Several to choose from**: a game keeps a list of arts and a setting's number;
  `choose_pointer(offered, value)` is the one asked for, or none (0, or past the list) for the
  system's arrow. Make and set it when the number or the game changes, never every frame.
- **Shown or hidden** stays `set_pointer_shown`'s and `pointer_hide.hpp`'s: a menu that draws its
  own arrow hides the pointer, picture and all.
- Our screenshots never hold the system's pointer: the `pointers` lab draws the made pictures over
  a page, at every scale and enlarged.

## Wheels, pedals, shifters and flight controls

A wheel reports raw axes and buttons, and nothing in the platform says which axis is the clutch
or which end of it is at rest. The device database gives each model (keyed by its USB ids) a row:
each axis's role and range (`lo` is the reading at the role's 0, so a pedal resting at +1 is
`lo = 1, hi = -1`), the buttons that are paddles and gears, and the wheel's lock-to-lock degrees.
A binding then says `role:clutch` and works on every wheel that has a row. A device with no row
gets only what cannot be wrong (a wheel's axis 0 steers; a flight stick's axes 0 and 1 roll and
pitch), and the player TEACHES the rest. For each role in turn, the game asks him to move the
control through its travel; the axis that travelled furthest is the role's, and its rest says
which end is `lo`. The learned row is saved in the same text the shipped rows are. Separate
pedals, a separate shifter, or a throttle quadrant beside a stick are devices of their own with
rows of their own, and one player holds all of them.

**Force feedback** is a desired state per device: up to eight playing effects, a gain and an
autocentre spring. The effects are the classic set (constant, ramp, sine, square, triangle,
saws, spring, damper, friction, inertia) with envelopes, delays and durations, and they are
pure functions of time and the axis's position, speed and acceleration (`effect_force`,
`force_at`, on `core::libm`). A racing game keeps a spring and a damper playing and updates
their numbers with the car's self-aligning torque each step (`update_effect`), so the motor is
never restarted. The platform's backend (`engine/platform/devices.hpp`) plays the sum as ONE
constant force on the device, updated every frame from the wheel's steering axis (its position,
and its speed and acceleration taken frame to frame), with the device's own autocentre switched
off; the simulated wheel plays the same sum on a rim with inertia and friction under a scripted
hand, so a lab charts what the player would feel (`input-ffb`).

## Gamepads: rumble, triggers, light, gyro, touchpad

Gamepads are read in the standard layout (SDL3's mapping database covers every common pad; M19b),
labelled by family for prompts, and told back through `Feedback`: two-motor rumble with a
duration, the triggers' motors, the light's colour and the player-number lights. The gyro reads
in rad/s as a `delta` source (gyro aiming), the accelerometer in m/s², a touchpad's fingers as a
pad's own fingers, and the battery's charge for a HUD.

A gyro at rest reads a small turn that is not there, its bias, which a gyro aim turns into a slow
creep. `unbias_gyro` (`gyro.hpp`) takes it while the device is still. Each slot's reading is
followed by a running mean. A reading within `rate` of the mean on every axis, with the mean
itself under `most`, counts as still: a slow steady turn is a hand, never a bias. After
`settle_s` of stillness the mean becomes the bias, refreshed for as long as the device stays
still. It is taken off the slot's reading in place, before the actions read it, so every `gyro:`
binding reads the turn the hand made. It is a pure function of the readings and the frame's
step.

## Touch

A phone or a tablet has no buttons, so the screen becomes controls (`touch.hpp`).

- **A floating stick** is centred where the thumb lands. A `trail` stick drags its centre
  behind a thumb that passes its reach, so the way back is never longer than the push.
- **A lever** starts at its `start` value under the thumb and moves as the thumb slides, so a
  skier's tuck can be held full by default and eased off. A `floor` below 0 gives it a second
  range under the first, past a `dead` band. That puts a brake under a throttle on one thumb,
  read as the lever's two halves (`touch:lever+`, `touch:lever-`).
- **Buttons and drags** (a look) complete the set.
- **Gestures** claim no finger. They watch another control (`of`) and read as buttons:
  - A **flick** is the watched thumb thrown up fast. It presses for longer the faster it was.
  - A **tap-and-hold** is a tap, then the thumb put back down and held.

The controls are read by bindings like any other source, so a touch layout and a pad drive the
same actions.

**Fall Line's thumbs** (`games/fall_line/controls/thumbs.hpp`) are this set:

- **The edge thumb** is a trailing stick on the left half. Its steer is shaped by a 1.15 curve,
  so a slight edge is a target.
- **The tuck lever** is on the right half, anchored full. A thumb on the glass is a tucked
  skier; sliding down stands him up, and further down skids him.
- **The jump** is a flick or a tap-and-hold on the lever's thumb.
- **Reset and camera** are two corner buttons.

The reaches are shares of the screen's height, so the controls are the same size under the thumb
on any phone. The default bindings name them, and the `fall_line` window reads the screen's
shape into them.

## Players and hot-plug

A device that comes out is not an error. Its slot is freed, whatever it held is released, and
the player who owned it is told (`lost`). The game pauses and asks for it back. A device of the
same model plugged in again returns to him (`returned`) before anyone else may take it. With
several players on one screen, a device joins the first free player when a button on it is
pressed, and a keyboard brings the mouse with it.

## The platform backend

`engine/platform/devices.hpp` (`open_devices`, over SDL3) is the backend a shipped game runs on.
With a window, `poll_input(window, snapshot, devices, queue)` reads the window's events and every
device's in one pump; with none, `pump_devices` does. It plugs one pooled keyboard and mouse,
opens every gamepad SDL maps (positional buttons and axes, which are SDL's numbering; the family
from the pad's type; gyro, accelerometer, touchpad and battery when present) and every other
joystick by SDL's joystick type (wheel, flight stick, throttle, or plain joystick, with raw axes,
buttons and hats), plugs a touch screen when it first reports a finger, and unplugs a device the
moment SDL does: a pad plugged in again is a new device with a new id. A device's `key` is its
USB ids (`vvvv:pppp`), so the device database's rows match the same wheel on every OS.
`set_relative_mouse` captures the pointer for a first-person look (the motion is then raw counts,
SDL's system scale off; `has_focus` says whether the window has the input focus) and `set_text_input` turns text events on. `play_feedback` sends each
frame's rumble, trigger rumble, light and player lights when they change (a held rumble is resent
before SDL's duration runs out) and streams the force to a force-feedback device.

**Headless**, SDL's virtual joystick driver plugs devices SDL treats as hardware
(`attach_virtual`, then `virtual_axis`, `virtual_button`, `virtual_hat`, `virtual_sensor`,
`virtual_touch`), and what feedback reached them is read back (`virtual_feedback`); `virtual_key`
and `virtual_mouse_motion` push a key and a motion through SDL's own queue for a window's pump.
`tests/platform_devices_test.cpp` and the `input-devices` lab run the whole path that way in the
GPU-less container. Force feedback on a real wheel cannot be exercised there (SDL has no virtual
haptic device); `haptic_level` is the part that can, and M19d measures real wheels.

## Recordable, replayable, testable

There are two records, at two levels:

- **The event log** (`event_log.hpp`, `ge-events 1`) records the DEVICES, frame by frame. A
  session on a real wheel is reproduced on any machine with no wheel, through new bindings or a
  new dead zone. An agent can also write one by hand as a script.
- **The input log** (`play/inputs.hpp`, `ge-inputs 1`) records the AXES a run was stepped on.
  It is what `ge replay` and `ge diverge` read.

A person playing through `engine/play/devices.hpp` writes the second from the first. Their
actions are paired with the spec's axes by name, the values are snapped onto the axes' grid as
an agent's are, and a press reaches exactly one step, however many steps the frame grants.
Everything above the backend is deterministic: the shapes, the ramps and the effects use
`core::libm`, and no clock is read but the events' stamps. So the same events give the same
actions on every machine, and the labs' digests hold them.

## Your controls recorded

A player who sees something wrong records their controls while they do it again, and whoever looks
for the fault plays them: the same map, the same place, and the game's own player does what they
did (`controls_file.hpp`, `controls_tape.hpp`, `platform/controls_deck.hpp`, row M186).

| Command | What it does |
| --- | --- |
| `controls_record [name]` | starts, from where the player stands; again, or `controls_stop`, stops and says where the file is |
| `+controls_record [name]` | on a key (`bind f7 +controls_record`): records while the key is held, each time to a file of its own |
| `controls_play <name>` | loads the map, puts the player in the place and plays; ESCAPE gives the controls back. Words after the name: `follow` or `exact` (§ A way followed), `clock`, `fast`, `nolook`, `nosettings`, `quit`, `log`, `report=<file>`, `record=<name>` (the run recorded as it is played: a script's for a film, [movies](movies.md) § A player's own movement) |
| `controls_play_here <name>` | the movement alone, from where the player stands on the map they are on: for a key (`bind f6 "controls_play_here jump"`) |
| `controls_at <s> <command>` | a command that far into the play-back: a screenshot, a `profile` |
| `controls_folder` | the folder shown in the file manager |

From a command line, in a container too: `<game> +controls_play run.controls nolook quit
report=out.json`. `secli controls show <file>` (or `ge`) lists every press with its time and the
longest pictures with what came in during them; `controls tidy` keeps one stretch.

**The file is text** to read and to change: `press w`, `mouse 12 -3`, `wait 500`. Each line carries
its own length of time, so a deleted line is cut out and the rest follows on. It is written as it
happens (a crash loses nothing) and loses its noise when it is stopped: the binds never pressed, the
console opened to stop it. A game started from a terminal prints the finished file there, one block
to copy; pasted into a file it plays as it is.

**What makes it the same**: the map and the place, the settings that were not at their default, the
keys' binds, each picture's length, and each picture's input. The game measures its frame by the
clock the deck gives it, so a machine that draws at another rate still steps the frames that were
recorded. **What can differ**: other players, bots and monsters, unless the game keeps its state and
its random seed beside the recording; and whatever the system does between the hand and the program,
since the played mouse never was a mouse. So a play-back says how far it strayed from the recorded
path and when it left it, and its longest picture against the recording's.

**Not a cheat.** A play-back asks the game whether it may before it starts and on every frame: never
on a server someone else runs, never under a competition ruleset. A game that does not answer plays
none.

**What a game does** (`ControlsHost`): one deck beside its devices; `deck.frame` right after
`poll_input`, and the clock it returns for the frame's length and for how long a key was held;
`describe` (the map, the skill, the seed), `place`, `sense` (scripts and the log), `load`, `ready`, `put`, `to_game`, `folder` and
`refuses_play`; `close` before it saves its settings.

## Another player's controls

While one watches a demo, a match as a spectator or a TV stream, `controls_record` and
`+controls_record` record THE PLAYER BEING WATCHED, into the same kind of file, played by the same
commands: his run by one's own player (`controls_watch.hpp`, `platform/controls_deck_watch.cpp`, row
M204). Time is the match's, so a pause adds nothing and slow or fast play-back changes nothing. It
ends by itself, and keeps what it has, when another player is watched, when time is skipped and when
he dies.

| What the source tells | What is recorded |
| --- | --- |
| His commands: our recordings and TV streams (`docs/tv.md` § Players' input), our servers (`docs/servers.md` § A watched player's commands), a demo a player recorded himself where its format keeps them | what he did, command by command. Commands lost on the way are filled in with the one before and counted |
| Where he was, and where he looked | the keys worked out: of every way to hold the keys, the one whose steps in the game's own movement stay nearest his way (`controls_fit.hpp`). A blast, a lift or a teleporter is no key's doing: the walk goes on from where he is then, and is counted |

A teleporter's turn is the map's and comes again by itself, so the view's first jump within 0.3 s of
one (20 degrees or more in a step) is written as no mouse movement. A game says `Watched::at_once`
for the moment he arrives.

The console and the file say which of the two it is, and how far worked-out keys stray. The binds and
the mouse's settings in the file are its own, so it plays the same under anyone's settings. A game
hands in `ControlsHost::watched` (every moment since it was last asked), `hands` and `moves`; a
server that hides something says so in `Watched::refused`.

The file holds his keys, not the match: a blow he took, a door someone had opened and a monster that
stood in his way are not in it, so the run leaves his path where one of them mattered.

### A way cut from a demo

The same recording without watching: a game's own CLI reads the demo and writes the file
(`controls_demo.hpp`, `cli/toolkit/controls_demo.cpp`, row M209).

```
secli controls find match.ged --start=quad --end="red armor"     who went that way, the quickest first
secli controls cut match.ged way.controls --player=fifi --from=61.5 --to=68
```

`find` takes a place as `x,y,z` or, where the game knows the map's things, by name. It lists each
time a player went from the one to the other alive, with his speed as he started: a way begun at a
run is not the same from a standstill. `cut` names his keys his own or worked out as above, and ends
early, saying why, where he dies. The times are the play bar's. A game hands in one
`ControlsDemoReader` for each kind of demo and offers "demo-controls".

`secli` reads every demo Shooter's Edge plays (`client/demos/demo_controls`), of any game and packed
too. The map's items go by the names their players say: `quad`, `"red armor"`, `mega`, `rocket`; a
part of a name is enough. What was there and is not when it is played stops the way: another player
he ran into, a door held open, a rocket jump without the launcher. Cut it from where he stands or
runs on the ground: begun in mid-air it starts late.

### A way followed

A way learnt from someone is to be GONE, not repeated to the last unit, so a file of another
player's is followed (`controls_follow.hpp`; its head says `play: follow`, and `controls_play way
follow` follows any recording, `exact` none). Before each picture the player's place is held against
where the recording was then. Beside the way, his view is turned up to 10 degrees so that the same
keys bring him back; behind it, the recording waits a picture, so that a jump comes at the edge and
not at its old time; ahead of it, two pictures go together. More than 64 units off for a quarter of
a second and it stops and says where: a door was shut, a lift was away, someone stood there.
What keeps drifting him to one side (a server that rounds places down) is summed up and steered
against, so he goes on the way and not beside it: a window with two units of room is passed.
`report=` tells it as `followed`, `lost`, `worst` and `last` (how far from the way's end he came to).

`controls_play_here` starts such a way only on its own map and within 48 units of its start, and
turns the view to it first. A fault that must come back exactly is played `exact`.

## Movement scripts

A MOVEMENT SCRIPT is a move written from nothing, for an agent or a player with a text editor
(`move_script.hpp`, the `move-scripts` skill). It plays by the same `controls_play` and
`controls_play_here`, with a recording's head (`map`, `set`, `bind`, `start`) and steps below it:

| Step | What it does |
| --- | --- |
| `hold w space`, `release w`, `release all`, `tap space [ms]` | keys and mouse buttons |
| `turn 90 [-10]`, `look 0 90`, `face x y [z]`, each `[over ms] [meanwhile]` | the view turned by that much, to a pitch and a yaw, to a point |
| `track x y [z]` | the view kept on a point until the next turning |
| `wait 500`, `until <test> [for s]`, `check <test>` | time, a wait for something to be so, a test that ends the script |
| `say`, `run <command>`, `repeat 4` ... `next`, `pictures 10` | a line in the log, a console command, a loop, each picture's length |

The tests read where the player is (`x`, `y`, `z`, `near x y within r`), how he moves (`speed`,
`up`, `ground`, `air`, `still`), where he looks (`pitch`, `yaw`) and how he is (`health`, `dead`,
`in lava`, `dry`), joined with `and`.

**He is steered by where he is.** The game answers `ControlsHost::sense` before every picture, and a
turning sends the mouse counts that are still missing, whole ones as a mouse does, so aim help, a
clamped pitch or a scale that is a little off leaves no error behind. An `until` that never comes
true fails after its limit, with the place, the view and the speed in the reason.

### The log

`controls_play <file> log` prints what happens, for a script and a recording alike, a line each,
every one beginning `controls` and the seconds (`controls_log.hpp`): the file's line as it begins,
where the player is four times a second (`log=0.05`: that often; `log=0`: never), and what befell
them: left the ground, landed (how long, how far, how high), hurt, died, stuck, moving again, entered
or left a liquid, carried by a teleporter. Without the word nothing is printed.

## Fall Line played by hand

`games/fall_line/controls` is Quake on the layer, and the shape a game repeats:

- **The actions and the defaults** (`bindings.hpp`). The `ride` context's actions carry the play
  contract's axis names (`steer`, `tuck`, `brake`, `jump`, `reset`), so `play::bind_axes` pairs
  them with no table between. The `app` context holds what only the window does (`camera`,
  `rebind`, `screenshot`). The defaults are a bindings file in the source (`kDefaultBindings`):
  A and D or the arrows steer through a ramp (a tap is a small turn), W tucks, S brakes, SPACE
  jumps, R resets, C the camera, F5 rebinds, F12 a screenshot; the left stick, the triggers,
  south and north on a pad; a wheel's steer, throttle and brake roles. A keyboard, a pad and a
  wheel play at once.
- **The player's file** is `bindings.txt` in the platform's per-user directory
  (`platform::prefs_dir`), the defaults until it exists. A file that does not read keeps the
  defaults and names the line.
- **The rebinding walk** (`rebinding.hpp`): F5 asks for each action in turn (steer left, steer
  right, tuck, brake, jump, reset, camera), captures the next deliberate input, keeps the slot's
  push and ramp, names any other action the source is also on, and saves the file. Escape stops
  it. The menu's keys page (M22d) will draw the same walk.
- **What is felt** (`felt.hpp`): a step's events pick a rumble pulse for every pad with motors (a
  landing by its load, a wipeout, a trunk brushed, a gate missed, another racer met, an injury,
  the finish). A pulse never cuts a stronger one short.
- **The run played by hand** (`by_hand.hpp`) is the play contract's own run, so a person's run is
  stepped, hashed and written down exactly as an agent's is. The `fall_line` window writes it as
  an input log when it closes (`runs/fall_line-<seed>.inputs` in the per-user directory, or
  `--inputs`), and `ge replay` plays it back to its digest. `--bot` hands the skis to the bot
  through the same loop. A sky the `sv_` cvars pick is skied too (the run opened on the map under
  it, `sim::open_run_on`), and that log is not one `ge replay` rebuilds from the seed.
- **A scripted session** (`script.hpp`): `--events=<ge-events file>` plays a device event log
  into the window's loop in place of the devices, and `--record-events` writes one. A scripted
  frame is granted the steps due by its time, counted in whole nanoseconds (`steps_due`), so a
  session steps the same run on every machine at any frame rate. `pad_session` holds an input
  log's axes on a simulated pad; through `kExactPadBindings` (no dead zone, no curve) every step
  reads back the log's own axes, so the bot's run held on a pad finishes the race on the bot's
  digest. `tests/fall_line_controls_test.cpp` and the `by-hand` lab hold that.

## Labs

| Lab | Kind | What it shows |
| --- | --- | --- |
| `input-shape` | picture | Each dead zone's output against the push on a diagonal and near a cardinal; the response curves; the key ramps over time |
| `input-controls` | scenario | A player's controls recorded at an uneven rate with one picture that froze, and played back frame by frame on a faster and a slower machine, without waiting and by the wall clock: how far each strays from the recorded path |
| `input-session` | scenario | A scripted session on a simulated keyboard, mouse, pad, wheel with pedals and touch screen, read through a skier's, a shooter's and a racer's action maps at once; written as an event log, read back and replayed to the bit; two players joining and a pad unplugged and returned; rebinding a shooter's jump by pressing; a pad's gyro bias settling while it is still and holding through a turn |
| `input-ffb` | scenario | Force-feedback effects on the simulated rim under a hand: a spring and a damper bringing it back (the settle time and the overshoot), a spring ringing, a constant pull held straight, a road's rumble |
| `by-hand` | drive | Fall Line's bot's run held on a simulated pad as a device session and played back by hand through the bindings: the steps that read other axes than the bot's (0), the finish and the digest, the log replayed; the pad's stick and trigger against the steer and the tuck; the rumble motors over the run; the default bindings as a table. Then the same run on a phone's two thumbs (`touch_session`): every step reads back what the thumbs gave (0 off), the steps where a thumb asks other than the bot, the jumps and those with no room for a tap, the finish and the log replayed; the edge thumb and the lever charted against the bot. Writes the sessions, the run's log and the defaults for the window and `ge replay` |
| `input-devices` | scenario | One script on a pad and a wheel played through SDL's own virtual devices (the platform's backend, headless) and through the simulated backend: a skier's and a racer's actions held to each other frame by frame (the largest gap per action, the 16-bit step); rumble, its end, the light and the player lights reaching the pad; the pad unplugged and plugged in again as a new device |
| `pointers` | picture | Mouse pointers made of small pictures (§ The pointer's picture) on a dark, a bright and a busy page with where each clicks, one at every screen scale, and one enlarged beside what stretching the plain size would give |

## Decisions

- **SDL3 is the platform backend** on every platform the engine ships to. It already reads
  keyboards, raw mice, every common gamepad (with its mapping database, rumble, trigger rumble,
  the light, the gyro and the touchpad), joysticks, wheels (its haptic API drives force feedback
  through evdev, DirectInput and IOKit), touch and pens, on macOS, Linux, Windows, iOS, iPadOS
  and Android, and it is already the engine's window. A backend of our own per OS would repeat
  that work for no gain. SDL stays behind `engine/platform`, and nothing above it includes it.
- **The model is ours, not the backend's.** Positional pad buttons, pooled keyboards, the
  32-byte event and the desired-state feedback are this engine's, so a second backend (Steam
  Input, a console's SDK) plugs in by writing events and reading feedback.
- **Actions combine every source.** There is no "active device" switch to get wrong. The last
  used device exists only to choose which prompts to draw.
- **Rows, not guesses, for wheels.** Their axis layouts vary by model and by driver. A row is
  either shipped from a measured device or learned by the player, and is never invented.
- **The force is a pure function, streamed.** Effects are evaluated in the engine, on our libm,
  so the simulated wheel, the charts and the real wheel all get the same force, and the backend
  streams it as one constant effect the driver holds between updates. The cost is the update
  rate: a spring evaluated at the frame rate (or the step's 120 Hz once a game updates it per
  step, M19d) instead of the driver's own loop. Uploading the conditions (spring, damper,
  friction, inertia) to the driver as SDL condition effects is the fallback if a measured wheel
  shows a stiff spring notching or oscillating at that rate (M19d measures it on real wheels).
