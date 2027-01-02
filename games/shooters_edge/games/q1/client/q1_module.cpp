// Quake's row of the client's game module table (client/module/client_module.hpp): its adapter,
// which the window, the web viewer and the demo video read Quake's content with, and nQuake's
// settings pack (`cfg_nquake`, nquake.hpp), its own settings (q1_cvars.hpp), and its recording
// formats with their conversions (q1_demo.hpp), and the Dzip archive its single-player recordings
// are shared in (q1_demo_dzip.hpp), the packings QuakeWorld's come in
// (net/mvdz.hpp, net/qwz.hpp), and its glyph sheet for the demo video's words
// (q1_caption_glyphs.hpp). Quake's own effects and HUD are the shared client's defaults.
//
// ge:summary Quake's row of the client module table: its adapter, settings pack and recordings
// ge:keywords client-module q1 module-row adapter qw-adapter
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q1/client/nquake.hpp"
#include "shooters_edge/games/q1/client/q1_campaign.hpp"
#include "shooters_edge/games/q1/client/q1_caption_glyphs.hpp"
#include "shooters_edge/games/q1/client/q1_corpse_marks.hpp"
#include "shooters_edge/games/q1/client/q1_cvars.hpp"
#include "shooters_edge/games/q1/client/q1_demo.hpp"
#include "shooters_edge/games/q1/client/q1_demo_dzip.hpp"
#include "shooters_edge/games/q1/client/q1_demo_sites.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q1/client/q1_face_marks.hpp"
#include "shooters_edge/games/q1/client/q1_film.hpp"
#include "shooters_edge/games/q1/client/q1_front_faces.hpp"
#include "shooters_edge/games/q1/client/q1_metadata.hpp"
#include "shooters_edge/games/q1/client/q1_skies.hpp"
#include "shooters_edge/games/q1/client/q1_trim.hpp"
#include "shooters_edge/games/q1/client/q1_watched.hpp"
#include "shooters_edge/games/q1/client/q1_windows.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "shooters_edge/games/q1/client/qw_demo_status.hpp"
#include "shooters_edge/games/q1/client/qw_metadata.hpp"
#include "shooters_edge/games/q1/net/mvdz.hpp"
#include "shooters_edge/games/q1/net/qizmo_files.hpp"
#include "shooters_edge/games/q1/net/qwz.hpp"

namespace shooters_edge::client {

namespace {

// QuakeWorld's servers mark whoever has a flag with an effect bit of its colour.
constexpr CarrierMark kFlags[] = {{.effect = 16, .picture = int(SignArt::red_flag)},
                                  {.effect = 32, .picture = int(SignArt::blue_flag)}};

constexpr std::string_view kMetadataGames[] = {"quake", "quakeworld"};
constexpr const ge::replay::metadata::DemoReader* kMetadata[] = {&kQwMetadataReader,
                                                                 &kQ1MetadataReader};
// Quake's recordings, or QuakeWorld's.
std::unique_ptr<DemoWords> metadata_words(const Demo& d, std::string_view name) {
  return d.state.format == DemoFormat::single ? q1_metadata_words(name) : qw_metadata_words(name);
}

// Qizmo's own archive for Linux, as its authors gave it out: shareware nobody passes on with a
// game, so it comes from the archives of the game's community that still keep it.
constexpr PackingFiles kQizmo = {
    .what = "Qizmo",
    .setting = "demo_qizmo_url",
    .sources =
        "https://www.quaddicted.com/files/tools/qizmo-2.91-intel-linux-glibc.tar.gz "
        "https://www.nisda.net/files/qizmo-2.91-intel-linux-glibc.tar.gz "
        "https://ftp.idtech.space/quaddicted/tools/qizmo-2.91-intel-linux-glibc.tar.gz "
        "https://web.archive.org/web/20060505041905id_/http://www.udpsoft.com/qizmo/2.91/"
        "qizmo-2.91-intel-linux-glibc.tar.gz",
    .sha256 = "70a9afe5dbf189647afd9a85cab433e2f9e2f109f2ece914c6b624a0cdaa32c6",
    .files = "compress.dat and qizmo",
    .version = "Qizmo 2.91 for Linux",
    .folder = &net::qizmo_folder,
    .missing = &net::qizmo_missing,
    .take = &net::qizmo_take};

// Multiview recordings packed by their own fields, and client ones packed by Qizmo, which are
// only read: with the player's own Qizmo.
constexpr DemoPacking kPackings[] = {
    {.word = "mvdz",
     .ending = "mvdz",
     .is = &net::is_mvdz,
     .unpack = &net::mvdz_unpack,
     .pack = &net::mvdz_pack},
    {.word = "qwz",
     .ending = "qwz",
     .is = &net::is_qwz,
     .unpack = &net::qwz_unpack,
     .look_in = &net::qizmo_look_in,
     .files = &kQizmo},
};

bool demo_trim(const std::vector<uint8_t>& recording, const TrimRange& range,
               std::vector<uint8_t>& out, std::string& error) {
  return range.format == DemoFormat::single ? q1_trim_single(recording, range, out, error)
                                            : qw_trim_client(recording, range, out, error);
}

}  // namespace

void q1_still_player(DemoState& s);  // q1_still_player.cpp
extern const ClientModule q1_client_module;
const ClientModule q1_client_module{
    .id = "q1",
    .metadata_readers = kMetadata,
    .metadata_games = kMetadataGames,
    .metadata_words = &metadata_words,
    .demo_trim = &demo_trim,
    .demo_begin_last = &q1_demo_begin,
    .demo_next_last = &q1_demo_next,
    .demo_words =
        "a single-player demo (it opens with the music track: digits and a newline), a "
        "client recording (a time and a record type 0..2) or a multiview recording (a "
        "milliseconds byte, a record type and the server data)",
    .archive = &q1_dzip_archive,
    .demo_sites = &q1_demo_sites,
    .packings = kPackings,
    .demo_record = &qw_demo_record,
    .caption_glyphs = &q1_caption_glyphs,
    .modelless_is_hidden = true,
    .sample_recording = &q1_sample_recording,
    .adapter = &qw_adapter,
    .film_cast = &q1_film_cast,
    .open_guest = &q1_open_guest,
    .sky_rows = &q1_sky_rows,
    .window_rows = &q1_window_rows,
    .still_player = &q1_still_player,
    .add_cvars = &add_q1_cvars,
    .convert_stream = &q1_convert_stream,
    .convert_words =
        "a .dem converts to a .mvd, a .qwd or a protocol 15 .dem, a .mvd to a .qwd or a "
        ".dem of one player's view, and a .qwd to a .mvd or a .dem",
    .corpse_marks = &q1_corpse_marks,
    .face_marks = &q1_face_marks,
    .front_face = &q1_front_face,
    .carriers = kFlags,
    .preset = &kNquakePreset,
    .campaign = &kQ1CampaignRow,
    .watched = &kQ1WatchedRow};

}  // namespace shooters_edge::client
