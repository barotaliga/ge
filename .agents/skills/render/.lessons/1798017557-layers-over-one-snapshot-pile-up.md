---
title: Layers that each read the same frame under them must add no negative and no zeroed channel
date: 2026-12-23
scope: kits/brush/app/material.wgsl
concepts: [material, blend, hdr, overlap]
---

A display-space blend worked out in the shader from a snapshot of the frame is right for ONE layer.
Several over one spot all read the same snapshot: "what is missing to white" is 0 in a channel at
white while the others add up layer after layer (orange fire went green), and "want less there"
gives negative light that sums below black. Look at overlapping sprites over a wall brighter than
white; one sprite over a dark wall shows nothing.

To see whether a light arrives at all, raise its strength 20 times before reading shaders: dim
means a constant, black means a mask.
