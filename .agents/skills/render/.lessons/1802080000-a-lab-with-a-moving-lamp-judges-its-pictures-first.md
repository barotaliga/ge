---
title: Compare plain pictures before a lab first sets a moving lamp; its light stays on the walls
date: 2026-12-24
scope: engine/lab/labs/gpu_assemble_lab.cpp, engine/lab/labs/gpu_relight_stage.cpp
concepts: [lab, living-light, guests, settle, picture-diff]
---

The living light spreads a guest lamp over many frames and lets it go as slowly. A lab that took its
stills with a lamp in them and THEN held "whole is the plain figure, bit for bit" found a quarter of the
picture changed, all of it the lamp dying down on the walls. Do the exact comparisons before the first
shot with a guest, and give a shot with one a dozen undrawn frames first.

A whole level's light takes minutes in the debug build: `gpu-assemble --near=<m>` keeps only the scene
round the figure and starts in seconds. Copy that before filming anything in a real map.
