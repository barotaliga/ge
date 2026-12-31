---
title: A Quake III bot hears what the rules send before the server empties it, in both servers
date: 2026-12-06
scope: games/shooters_edge/games/q3/server/q3_brain_chat.cpp
concepts: [q3-brain, bot-chat, heard-lines, brain-hear, talk-button, se-q3-brain]
---

- The game's own bots hear chat through the texts the rules send players (`Q3Game::out`). The
  window's server empties that list in `drain` and the dedicated server in `carry_asks`
  (games/q3/net/q3_serve.cpp), and a borrowed server's `drain` never empties it. So the brains read it
  at the top of `drain` from a cursor (`Q3Game::out_heard`), and both places that empty the list
  set the cursor back to 0.
- The shared command (`ge::shooter::MoveCmd`) has no talk button. A typing bot's brain sets the
  talk bit of `Q3Hand::buttons` and `q3_command_of` passes it on as the game's talk button, which
  puts the balloon over its head.
- Chat is rare at the characters' own chances (a 120 s match on q3dm17 says one or two lines).
  Run `se-q3-brain --set="bot_fastchat 1"` to see every kind of line; the lab's "what the bots
  said" table lists them with the time.
