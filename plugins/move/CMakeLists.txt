# Character movement for the first-person games (skill: move, docs/movement.md): the knobs and
# presets, one step of a moving body over a trace callback, the box and mesh worlds, the strafer
# and the scenarios. Deterministic, no platform; a game binds the knobs to its console and answers
# the trace with its own world. GPL-3.0-or-later (LICENSE.md): the shooter kit's move, kept off the
# MPL side; a game of another kind writes its own movement.
ge_add_plugin(move ENGINE core console APP lab audio net)
