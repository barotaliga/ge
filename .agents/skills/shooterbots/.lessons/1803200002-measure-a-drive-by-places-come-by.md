---
title: Drive a plain walker beside a trained net before believing the net's score
date: 2026-12-24
scope: games/shooters_edge/labs/se_botml_lab.cpp, games/shooters_edge/client/demo_rows.cpp, bot/brain/net_pilot.cpp
concepts: [bot-ml, net, se-botml, se-botnet, measure, baseline, imitation, knock, stall, drive]
---

A plain walker (the forward key, the view turned at the goal) scored like the net on `se-botml`'s
drives, and that showed the measure was wrong: a turn on the spot held the progress for ever.
Four times the recordings changed the held-out agreement by nothing and the drives by little; rows
that show the way back onto a path (`RowKnock`) changed them at once. Judge a net by the drives and
then in a real bot (`se-botnet`, seeds 1 to 4 on three maps), never by its agreement. When the net
"stands", look at who should have taken over: near a route's end nobody did.
