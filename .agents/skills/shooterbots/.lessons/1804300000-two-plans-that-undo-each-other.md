---
title: A bot that stands still has two rules that undo each other
date: 2026-12-24
scope: bot/brain/way_gates.cpp, bot/brain/pilot.cpp, bot/brain/pilot_rim.cpp, bot/brain/keyboard.cpp
concepts: [quake, campaign, stall, brink, slime, wade, door, plan, frames, e2m5, e1m8, e4m5]
---

Each long stall on e2m5, e1m8 and e4m5 was two parts of the bot answering the same question
differently. The nav proved a walk through slime at the ankles and the brink guard refused the step
into it; the plan took a door as open and, from that plan, as shut. Read the frames' last word ("by
brink", "by uturn") beside the next two route nodes: a guard's word with the same nodes for seconds
is the guard refusing a proved link. Fix the one that knows less, for that link alone.
A map that did better before may have been lucky: look for the same stall, shorter, in the old
build's frames before hunting the change that broke it (e4m5 stood there in both).
