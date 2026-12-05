---
title: One function makes a trained net's input, for the recorded person and for the bot alike
date: 2026-12-04
scope: genres/shooterbots/net_view.hpp
concepts: [bot-ml, net, net-view, training-rows, imitation, client-recording, commands]
---

A net taught on people's recordings is only as good as the match between what it was shown in
training and what it is shown in play. So the input is made by ONE function (`net_view`), called
by the rows reader over a recording and by whatever drives a bot, and the file formats carry its
version (`kNetViewVersion`): change the view, raise the version, and an old net is refused rather
than run on inputs it never saw. Only a client recording keeps the player's commands
(`DemoState::commands`); the view's goals are hindsight (where the person first was 192 and 768
units away later; by distance, since a goal by time tells the net his speed and a still body then
waits for ever), so at run time something else (a route, a person's path) must supply them. `make lab`
builds every test and overruns a cloud session's disk: build the `labs` target and run
`build/debug/labs se-botml ...` directly.
