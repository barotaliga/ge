---
title: What a material that failed to read draws depends on who asked for it
date: 2026-12-03
scope: genres/brush/material.cpp
concepts: [material, refused, part-read, stand-in, skin-file, entity-material, material-book]
---

A definition that stops reading (a stage's picture missing, an unknown word) was kept as a bare
refused material and drawn as the stand-in everywhere. That is right for a map's surface and for
a model's own material. A skin file's material is asked for another way in the game and gets the
definition as far as it read: the general words and whole stages before the fault. A hat whose
second stage (a glow) names a missing picture is drawn by its first stage.

**The rule:** keep both answers in the book (`find` for the refused one, `find_part_read` for
what read), and let the caller say which it draws (`Unread`). Do not decide once in the reader:
the same name can be asked for both ways in one scene, so the scene keeps two rows.

**How it was found:** every figure of the game drawn beside the game's own frame; one fell to
99.8% with a red patch where its hat is.
