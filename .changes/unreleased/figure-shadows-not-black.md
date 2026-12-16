---
type: Fixed
title: Figures' shadows keep the room's bounced light and fall only where the world's do
---

In the modern look over the map's lightmaps, a shadow cast by a box or a player keeps about a third of the light it hides, as a room bounces it back in, so it is never solid black; the map's unseen fill lights cast soft shadows; and a passing light that throws no shadow of the walls throws none of the figures either, so a shadow no longer falls through bars and walls that cast none. Under classic enhance's rebaked light, water now lets the light through, so the floor and walls of a pool are lit like the room above them (rebuild the cache's lightmaps to see it), and where a rebake still saw no light the map's own light is used.
