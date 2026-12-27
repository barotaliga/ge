# What the shooter's games read of the bots (ge::shooterbots): the nav proven by the move, the
# senses' sight, the aim's skills, temperament and traits, team talk's meanings, item tables and
# arsenals, the maps' book, hot spots, people's hops, and the trained nets' rows and weights, on
# engine/ai's hands (skills: shooterbots, bots); and the player of single-player levels, a game of
# engine/play's level run (solo_game.hpp). The brain that plays them is bot/brain (sebot).
ge_add_genre(shooterbots ENGINE core ai play prof PLUGINS shooter brush)
# The where head that ships with the bots and that a server refining its own starts from
# (where.hpp `where_net_shipped`), compiled in.
include(${PROJECT_SOURCE_DIR}/cmake/EmbedBinary.cmake)
ge_embed_binary(ge_shooterbots shooterbots_where_net ${CMAKE_CURRENT_SOURCE_DIR}/nets/where.genet)
