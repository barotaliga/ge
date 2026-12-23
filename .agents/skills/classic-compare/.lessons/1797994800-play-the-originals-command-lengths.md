---
title: Drive our gun lab with the original client's own command lengths before calling a pace or a spread wrong
date: 2026-12-23
scope: games/shooters_edge/rtcw/labs/rtcw_lab_range.hpp, genres/shooter/labs/gun_range_report.hpp
concepts: [weapon, rate, spread, command, usercmd, cadence, gun-range, aim-spread, reload]
---

A gun fires at the end of the command its wait is over in, and its aim settles by the length of each
command. An even 11 ms made four guns of one game look wrong that were right. Before reading the rules:

- log the original's own command times for a few hundred commands and play those lengths (90 pictures a
  second there: 9 and 12 ms by turns, one in a hundred out of turn);
- arm the gun the way a switch does (its aim least steady), and give the player the settings the
  original's client sends (reload by itself), or a full clip is never loaded again;
- a mark on a far wall is told in whole units short of the true line: a sway under 0.5 thousandths
  reads as none;
- the original runs over twenty times real time with `r_norefresh 1` set once the map is up, so a minute
  of each of 18 guns takes under a minute.
