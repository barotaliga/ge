# replay-keys-overlay: questions

The engine's replays (engine/replay, with the HUD kit in engine/hud) gain the keys overlay any game
can show over a recording that keeps its players' input (the commands track a replay file already
carries): the watched player's move keys, jump, fire and the other buttons lit while pressed, and
the pointer's path over the last moment. A game adds only where its own recordings keep commands
(a reader handing the engine the same command list) and the words a player reads when none are
kept. The pictures every lab digest takes of the overlay must stay unchanged.

1. What does the overlay read from a recording, and what does it note about the whole list once it
   has it?
2. Where does the list come from when the recording is not a replay file, and what happens when
   there is none?
3. Given a player and a time, which command is shown, and which commands make the pointer's path?
4. How is the path built from those commands, and what does it use when the recording kept no raw
   pointer counts?
5. How are the move keys and the jump and fire keys placed, sized and lit?
6. Which other buttons get a key, how are they labelled and sized, and how do they wrap?
7. How is the path drawn in its box, and what marks and labels the box?
8. What does a single key look like lit and unlit?
9. What does the drawing call return?
