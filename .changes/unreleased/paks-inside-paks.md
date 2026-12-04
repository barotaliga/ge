---
type: Added
title: Paks inside paks
---

An archive can hold other archives. A pack or zip mounts the `.pak`, `.pk3` and `.pkz` files in its own top folder as if they lay in the game folder, so a whole game or a set of add-ons ships as one file and every file inside is found as before. Map packs can travel the same way: `maps.pak` holding `maps/2forts5.pak` or just `2forts5.pak` is enough for every game to find the map, and a server still offers that map's pack as one download.
