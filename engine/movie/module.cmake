# The movie maker (engine/movie, docs/movies.md): a film written as a text file (.ges) turned into
# a timeline any moment of which is a pure function of the time: the actors, the camera with its
# lens, the subtitles, voices and music. The game answers what its figures can do (movie/stage.hpp)
# and draws the frames. No GPU and no platform. Simulation code: its frames feed lab digests.
# Published as ge::movie.
file(GLOB GE_MOVIE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/movie/*.cpp)
add_library(ge_movie STATIC ${GE_MOVIE_SOURCES})
target_link_libraries(ge_movie PUBLIC ge_core ge_camera ge_assets ge_audio ge_input ge_replay ge_ui ge_vfs ge_console ge_overview ge_face ge_ragdoll)

# The film maker's guide, which a player's CLI prints (`movie guide`) and `ge skills sync` writes.
ge_embed_binary(ge_movie kMovieGuide consumer-skills/movie/SKILL.md)

ge_module(ge_movie EXPORT movie SIMULATION)
