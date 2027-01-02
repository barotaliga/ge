# The first engine generation's technology, shared by every game on it (skill: gen1): maps of flat
# rooms read into the neutral form (kits/sectors) with their tree, grid and sight table; pictures kept in
# columns, wall pictures built of patches, floors, sampled sounds;
# the fixture writers. It reads lumps by their bytes: the archive is the engine's (engine/vfs) and
# the names, limits and tables are the game's, handed in.
# Its lab opens an archive to draw a map (APP lab vfs).
ge_add_genre(gen1 ENGINE core PLUGINS sectors APP lab vfs)
