# The third engine generation's technology, shared by every game on it (skill: gen3): text and
# info strings, console lines, the script tokenizer and its preprocessor, info lists, key names;
# the wire's bit stream, adaptive packing, channel, connectionless packets, delta codec, a
# server's answers to browsers, client and server messages, and the packs told to clients (their
# ids are MD4 words, kits/brush's); the entity space over the shooter kit's vectors, its map half
# over a brush tracer, and a server's sight; the bot map (.aas), its places asked, routes,
# detours and the move foreseen; the bot library's settings, characters, chat, fuzzy weights and
# records, its world, hands, goals, weapons and moving, and the bot map built from any map
# file over a body record; the brush contents bits; the answers every hosted module shares; the
# screen a hosted client game and menus draw on, their films and the .roq reader; the client
# recording, the multi-view broadcast and its TV wire; a 2D material's stages as layered boxes; the
# menu language read, its fonts and its pieces; a model at each level of detail; the graph of a
# joined game's connection.
# Its app/ half (ge_gen3_app, with the GPU, over the brush world's renderer) is models drawn as
# meshes of the classic picture: a model's look, the mesh list, a model on a frame by its eyes.
# The parts still in Quake III Arena's module move here row by row (docs/goals/M114.md § Survey).
ge_add_genre(gen3 ENGINE core assets net vfs console ui hud replay server PLUGINS brush shooter progs morph
  APP render gpu)
if(TARGET ge_gen3_app)
  target_link_libraries(ge_gen3_app PUBLIC ge_brush_app)
endif()
