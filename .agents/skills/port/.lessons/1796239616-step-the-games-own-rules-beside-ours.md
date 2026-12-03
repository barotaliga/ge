---
title: Hold rules to the game by stepping its own compiled rules beside ours and comparing everything after every step
date: 2026-12-02
scope: porting/parity
concepts: [parity, rules, module-vm, q3, reference-run, coverage, hidden-state]
---

Quake III Arena's rules (M65j) were too big for cases answered one by one: the state is the test.
What worked was the game's own rules built unchanged as a compiled module and run on our module
VM (`porting/parity/q3-game/`), with every world question it asks answered from OUR entity space,
so the two can only differ in the rules. One scripted match feeds both, and after EVERY step the
harness compares everything, not only what goes on the wire: the rules' own fields of every entity
read out of the module's memory by offset, each player's state, the numbered texts, the commands
sent, the log. A difference then shows on the step that made it, with the field's name, which is
what made seven real differences an hour's work each (a push's direction made a unit vector twice
was invisible on the wire for hundreds of frames).

Three things made it pay:
- **Compare hidden state.** A wrong private timer agrees on the wire until the match is long
  over; by then a hash only says "different".
- **Widen the scripts by coverage, not by imagination.** Compile the rules with the compiler's
  coverage, play every script once, and read the never-run lines: each names a situation to
  stage. The seven matches reach 97.5% that way; the rest is named in the harness's guide with
  the reason.
- **Probe before restaging.** A scripted player that "does nothing" is usually the rules saying
  no (a respawn with attack held ignores every button until all come up; a seat change is refused
  for five seconds; `give all` leaves the hook out). Print the player's state and the commands
  sent to him over the frames in question before moving a row.

The tree keeps only our side: the scripts, the run and a sampled hash of every step
(`tests/golden/shooters_edge_q3_game.txt`), written by the harness when nothing differs.
