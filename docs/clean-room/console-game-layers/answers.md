# console-game-layers: answers

## 1
Fixed layers, lowest first: engine (any game's: the window, pacing, camera, console, screenshots,
the HUD kit), shooter (every shooter's: move buttons and mouse look, a recording's transport),
classic (the classic games' shared picture and session settings), shell (the program's own: its
HUD, menus, cooperative play, the held weapon). On top, one game layer: the text "game:" followed by
the loaded game's id. A layer is a game layer exactly when its name starts with "game:". Before any
game is loaded the program's record of the game layer is empty. (read)

## 2
The scope is the game's base folder name in lower case (as a player types it before a colon to give
that game its own value of a common setting), taken from the game's content row, or the game's id
in lower case when it has none. It is set on the settings table every time a game's settings are
added, before anything is registered, so the game's own values sit over the common ones. (read)

## 3
In order: record the game layer's name; set the scope (answer 2); add the shared settings if they
are not there yet (answer 4); open the game's layer, so everything registered until the end belongs
to it; reset every program value that only some game's settings set (the program resets these to
"no game sets this": its chat extras, its console view's game-chat mode, stamps and list mode, its
session's per-game parts while keeping what the frames have seen and the parts every game shares,
its held weapon's frame and model, its mouse acceleration rule and partial key counting); set aside
every other game's longer-lived state (answer 5); set aside every other game's own screens; reset
the rules view; clear any game's own key names and its line for an unbound key; then call the
loaded game module's own registration (when the module has one); finally hook the crosshair picture
reader to this game's files and clear its cache. Each game's registration says, per name, how it
meets the layers under it: the same setting (with the game's default and words), the game's own
meaning (the lower setting waits while the game is loaded), a synonym, or a name of its own; a name
that meets a lower one without saying so is a clash that a test fails, and nothing is printed to
the player. (read)

## 4
Every classic game's session settings, the held weapon's length, last-fired and see-through
settings, and the 2D switch and graph are registered once, in the classic layer, the first time
any game's settings are added (detected by one of the session settings not yet existing). They
stay across switches. (read)

## 5
A game module may keep state that must outlive a switch (a log file and a wrapped console sink,
made once). It derives from a base with a virtual "set aside" (doing nothing by default) and a
virtual destructor. The program keeps a map from game id to that state (ordered, with transparent
lookup), filled by the module's own registration the first time its game loads. Whenever a game's
settings are added, every entry whose id is not the loaded game's is set aside (its settings off), and
the loaded game's entry is left for its registration to take up again. (read)

## 6
Drop the current game layer if there is one, counting the settings and names removed (0 when there
is none). Count the table's settings plus synonyms. Add the new game's settings (answer 3). Return
the removed count plus how many settings and synonyms the table gained. (read)

## 7
Note every setting in the current game layer whose value is the game's own: those that met nothing
below, or whose most recent meeting with a lower one was not "the same setting" (a same setting's
value is the series' and is left). Keep each one's name and value. Drop the game layer (when there
is one), run the reading, add the game's settings again (answer 3), then set each noted name back to
its noted value as a local change. So a shared config is read in the series' meanings, and the
game's own values from a config read earlier come back. (read)
