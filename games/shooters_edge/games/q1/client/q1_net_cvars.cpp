// Quake's own join settings (q1_net_cvars.hpp).
//
// ge:summary Quake's join settings: what a connect asks for, the switch rules, the client's port
// ge:keywords q1 qw cvars add_q1_net_cvars
// ge:skill console net
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#include "shooters_edge/games/q1/client/q1_net_cvars.hpp"

#include "shooters_edge/net/download_cvars.hpp"

#include <utility>

namespace shooters_edge::client {

namespace con = ge::console;

void add_q1_net_cvars(con::Console& c) {
  // The community's mirror of every map, its free builds of the game's own, and the free builds of
  // the rest.
  net::add_map_sources_cvar(c,
                            "https://maps.quakeworld.nu/all/ https://maps.quakeworld.nu/gpl/ "
                            "github:fzwoch/quake_map_source/bsp");
  c.cvars().add_synonym("cl_net_clientport", "net_clientport");  // the client's own port
  c.cvars().add({.name = "cl_novweps",
                 .fallback = "0",
                 .flags = con::kArchive,
                 .help = "Whether you tell servers not to show the weapons players carry.",
                 .kind = con::CvarKind::boolean,
                 .values = "0: they may (the default); 1: they show none, from the next connect",
                 .related = "r_drawvweps"});
  c.cvars().add({.name = "cl_pext_weaponprediction",
                 .fallback = "1",
                 .flags = con::kArchive,
                 .help = "Whether you ask servers for your weapon's state, so your shots show "
                         "as you fire.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: ask (the default); 0: don't, from the next connect"});
  c.cvars().add({.name = "cl_pext_lagteleport",
                 .fallback = "1",
                 .flags = con::kArchive,
                 .help = "Whether the moves you made before a server's turn reached you go where "
                         "you now face, so a teleporter never walks you the old way.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: they do, on servers that offer it (the default); 0: they go the old "
                           "way for a moment, from the next connect"});
  c.cvars().add({.name = "cl_native",
                 .fallback = "1",
                 .flags = con::kArchive,
                 .help = "Whether you join our own servers through the engine's secure link, "
                         "the game the same either way.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: through the link where a server offers it (the default); 0: the "
                           "classic way, from the next connect",
                 .related = "connect"});
  for (const auto& [name, help] :
       {std::pair{"w_switch", "The best weapon a server may switch you to on picking one up."},
        std::pair{"b_switch",
                  "The best weapon a server may switch you to on picking up a "
                  "backpack."}})
    c.cvars().add({.name = name,
                   .fallback = "",
                   .flags = con::kArchive | con::kUserInfo,
                   .help = help,
                   .kind = con::CvarKind::text,
                   .values = "\"\": the server's own rule (the default); 1..8: up to that weapon's "
                             "number",
                   .related = "w_rank"});
  c.cvars().add({.name = "w_rank",
                 .fallback = "",
                 .flags = con::kArchive | con::kUserInfo,
                 .help = "The order a server that asks picks your best weapon in, the best first.",
                 .kind = con::CvarKind::text,
                 .values = "\"\": the game's own order (the default); TEXT: weapon numbers in a "
                           "row, 7853421: rockets, then lightning, then the super nailgun",
                 .related = "w_switch b_switch"});
}

}  // namespace shooters_edge::client
