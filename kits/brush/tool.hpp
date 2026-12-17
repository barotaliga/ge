// THE `brush` TOOL, run through `ge tool brush -- <command> ...`: a map's contents from the command
// line, for an agent that wants to know what a map holds before it draws or plays it. Every command
// prints one JSON object on the output and exits 0 when it answered, 1 when a map was refused or
// missing (the object's "error" says why and what to do), 2 on a usage error.
//
//   info <map>      the family, the counts (vertices, surfaces, textures, lightmaps, leaves,
//                   clusters, models, clip nodes, entities), the texture sequences and the BSPX
//                   lumps
//   ents <map> [--class=<glob>] [--near=x,y,z [--radius=<units>]]   every entity block (or those
//                   whose class matches the glob, `light_torch*`) as key/value; with --near only
//                   those within the radius (256 by default) of the point, nearest first, each with
//                   its distance, a brush entity measured to its box and given the box
//   liquids <map> [--deepest]   the map's pools of water, slime and lava, deepest first: each one's
//                   kind, box, depth, narrowest side and leaves (survey.hpp); --deepest only the
//                   deepest at least 32 units across both ways (an eye fits), else the deepest
//   slice <map> --x=|--y=|--z=<units> [--step=<units>]   the leaf contents on that plane as rows of
//                   characters (`.` empty, `#` solid, `~` water, `%` slime, `!` lava, `^` sky)
//   check          every `.bsp` on the search path read (and every map held only by its map pack),
//                   its counts, and every refusal named
//   trace <map> --cases=<file> --out=<file> [--rules=q2|q3]   a file of queries answered through
//                   the map's brushes and curved patches (trace.hpp), by the map's own collision
//                   rules or the game's named: a line `T` and fourteen words is a sweep (start,
//                   end, mins, maxs: twelve floats; the mask; the model), a line `C` and four the
//                   contents at a point (three floats; the model). Every word is eight hex digits,
//                   a float by its bits. The out file repeats each line with the answer after a
//                   `|` (a sweep's all solid and start solid, fraction, end, plane, surface flags
//                   and contents; a point's contents), so two answers are held to each other by
//                   text. `--patches` in place of `--cases` writes every patch's solid instead
//                   (`P` its surface, counts and bounds, `p` a plane, `f` a facet's borders).
//   grid <map> --out=<file>   every curved patch's drawn grid as text (patch_mesh.hpp): its
//                   size, each line's level of detail, each vertex's place, coordinates, normal
//                   and colour, a float by its bits, so two grids are held to each other by text
//   picture <file.jpg|.tga|.png>... [--out=<file>]   each picture file read as a texture is: its
//                   size and the FNV-1a hash of its RGBA bytes (a file that will not read with
//                   the reason); with --out a line a file, so one decode is held to another by
//                   text
//   material <file.shader>... [--name=<material>] [--pictures=<list>] [--videos=<list>]
//                   [--no-join] [--no-add] [--out=<file>]   material scripts read as a 46-family
//                   game reads them (material.hpp), the scripts in the game's listing order: the
//                   counts and every refused material with its reason; with --name one material
//                   as text; with --out every material as text in that file. --pictures and
//                   --videos name a file of the pictures and videos that exist, one a line
//                   (without --pictures every picture is there; without --videos no video plays);
//                   --no-join keeps the first two stages apart, --no-add only added ones
//   help           the commands and flags
//
// A <map> is a file on disk, or with `--root=<dir> --game=<name>[,<mod>...]` a name on that search
// path (vfs/search.hpp: `maps/start.bsp` in any case), read out of its map pack (`maps/start.pk3`,
// vfs/map_pack.hpp) when no mounted file holds it. `check` needs the search path. Nothing read
// is written anywhere but the file `--out` names: the answer is counts and names.
//
// ge:summary The brush tool: a map's counts, entities near a point, liquids, a slice, maps checked
// ge:keywords brush bsp tool executable info ents entities check json search-path ge-tool map-pack
// ge:keywords near radius liquids deepest slice cross-section class-glob trace cases rules patches
// ge:keywords picture jpeg tga decode hash material shader script grid patch-mesh
// ge:keywords texture-sequences bspx counts classname
// ge:skill brush agent-interface
// ge:test tests/brush_tool_test.cpp
#pragma once

#include <ostream>

namespace ge::brush {

// The `brush` executable's main: argv[1] the command, then its words and flags.
int bsp_main(int argc, const char* const* argv, std::ostream& out);

}  // namespace ge::brush
