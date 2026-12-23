Status: open
Milestone: **Return to Castle Wolfenstein's maps, figures, movement and sounds in the older games**: `cr_player`, `cr_physics`, `cr_player_collision`, the announcer and its maps with the played game's items
Exit: one of its match maps and one campaign map played under Quake's, Quake II's and Quake III Arena's rules; its soldiers drawn as every player
Labs: `se-remix`, `se-remix-physics`

Its maps are the third family's, which `client/remix_arena_map.hpp` already turns into Quake's words: what is
missing is its items' roles (`profiles/remix.hpp`) and its own movers and triggers. Its figures are skeletal, so
`figure_parts.hpp` needs a source beside the three-part one. Its movement's numbers come over a record its
module fills, as its weapons' do.
