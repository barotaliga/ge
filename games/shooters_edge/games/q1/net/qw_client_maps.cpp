// The scripted QuakeWorld client, the version of the map it joins with (qw_client.hpp).
//
// A map's name may stand for several files: a later release's, one rebuilt from its sources. A
// server takes only its own version, by the checksums in the first `prespawn`, and drops a client
// with another, naming its own two checksums. The window then joins again with those as
// `ClientConfig::wanted`, and the copy that has one of them is sent: the player's own, one kept
// from before, else one fetched and kept beside his (never over it): the server's own file, from
// its web address or its channel, and when it hands none out, the player's map sites
// (`cl_map_sources`), of which a copy of another version is passed over. A map he has no copy of
// at all goes to the sites the same way, once the server has turned it down.
//
// ge:summary The scripted QuakeWorld client's map version: chosen by checksum, fetched, refused
// ge:keywords qw-client map-version map-checksum choose_map_version take_version refusal_words
// ge:keywords map-sites cl_map_sources ask_map_sources take_source_version wanted-version
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_join_test.cpp
#include "shooters_edge/games/q1/net/qw_client_internal.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::net {

using namespace detail::qw_client;

namespace detail::qw_client {

namespace {

// "dm4" of "maps/dm4.bsp" ("" when the path is no map's).
std::string map_word(const std::string& path) {
  if (!path.starts_with("maps/") || !path.ends_with(".bsp") || path.size() < 10) return "";
  return path.substr(5, path.size() - 9);
}

// What the server has said of the map so far.
struct Told {
  MapWanted wanted;
  std::vector<uint32_t> refused;
};

bool holds(const std::vector<uint32_t>& sums, uint32_t sum) {
  return std::find(sums.begin(), sums.end(), sum) != sums.end();
}

// The checksum a copy of `map` is sent with: by the server's own numbers, when it named them, else
// anything it has not refused. None: not to be sent.
std::optional<uint32_t> sum_to_send(const Told& t, const std::string& map,
                                    const MapChecksums& sums) {
  if (t.wanted.map == map && !t.wanted.sums.empty()) return sum_wanted(map, sums, t.wanted.sums);
  const uint32_t sum = sums.ok ? sent_checksum(map, sums) : 0;
  return holds(t.refused, sum) ? std::nullopt : std::optional<uint32_t>(sum);
}

Told told_of(const QwClientEnd& c) { return {c.cfg.wanted, c.cfg.refused}; }

}  // namespace

// The checksum a version of the map sends (0: not a map that reads).
uint32_t version_sum(const std::string& map, const std::vector<uint8_t>& bsp) {
  const MapChecksums sums = map_checksums(bsp);
  return sums.ok ? sent_checksum(map, sums) : 0;
}

// A server's reason for a drop in a player's words: a map it refused (its copy and the player's
// are other versions of it, as a later release's maps are, or he has none) said plainly, with what
// he can do. It is the last word only when no other version was left to join with.
std::string refusal_words(const QwClientEnd& c, const std::string& why) {
  const std::string map = map_word(wanted_version(why).map);
  if (map.empty()) return why;
  const bool sites = !c.cfg.map_sources.empty();
  const std::string nowhere = sites ? ", and none of your map sites (cl_map_sources) has it" : "";
  if (c.map_lacked)
    return "you don't have " + map + ". The server does not hand it out" + nowhere +
           ". To play here, put " + map + ".bsp in your maps folder";
  return "the server plays another version of " + map +
         " than yours. It does not hand its version out" + nowhere +
         ". To play here, ask the people who run the server where its " + map + " is from";
}

// The version the first `prespawn` sends (ClientConfig::map_versions): the one this server took
// last, else the player's own copy, else the next kept one, none that the server would refuse;
// with none left, the server's own is wanted first (`fetch_version`).
void choose_map_version(QwClientEnd& c) {
  c.map_version.clear();
  c.map_sum = 0;
  c.fetch_version = false;
  if (c.models.size() < 2 || c.models[1].empty()) return;
  const std::string& map = c.models[1];
  struct Copy {
    std::string path;  // "" the player's own
    MapChecksums sums;
  };
  std::vector<Copy> have;
  if (const std::vector<uint8_t> own = game_file(c, map); !own.empty())
    have.push_back({"", map_checksums(own)});
  if (c.cfg.map_versions)
    for (const auto& [path, bytes] : c.cfg.map_versions(map))
      have.push_back({path, map_checksums(bytes)});
  const std::optional<uint32_t> last =
      c.cfg.remembered ? c.cfg.remembered(map) : std::optional<uint32_t>();
  if (last && !holds(c.cfg.refused, *last))
    for (const Copy& h : have)
      if (sum_wanted(map, h.sums, std::span(&*last, 1))) {
        c.map_version = h.path;
        c.map_sum = *last;
        return;
      }
  const Told told = told_of(c);
  for (const Copy& h : have)
    if (const std::optional<uint32_t> sum = sum_to_send(told, map, h.sums)) {
      c.map_version = h.path;
      c.map_sum = *sum;
      return;
    }
  // None the server takes (or none at all): its own fetched, kept as a version when the player
  // has a copy of his own.
  c.fetch_version = !have.empty();
  if (!have.empty() && have[0].sums.ok) c.map_sum = sent_checksum(map, have[0].sums);
}

bool take_version(QwClientEnd& c, const std::vector<uint8_t>& bsp) {
  const std::string& map = c.models[1];
  const MapChecksums sums = map_checksums(bsp);
  const std::optional<uint32_t> send = sum_to_send(told_of(c), map, sums);
  if (!send) return false;
  const uint32_t named = version_sum(map, bsp);
  const std::string kept = c.cfg.keep_version ? c.cfg.keep_version(map, named, bsp) : std::string();
  c.downloaded[kept.empty() ? map + "#" + std::to_string(named) : kept] = bsp;
  c.map_version = kept;
  c.map_sum = *send;
  return true;
}

bool ask_map_sources(QwClientEnd& c, bool version) {
  const std::string map = c.models.size() >= 2 ? map_word(c.models[1]) : std::string();
  if (c.sources_asked || map.empty()) return false;
  // A page's own way to it: its hub, which looks on the sites for it.
  if (version && c.cfg.version_from && !c.cfg.wanted.sums.empty()) {
    c.sources_asked = true;
    // The refusal's two numbers come in either order (servers differ), and a free build of a
    // released map answers to one of them alone.
    for (const uint32_t sum : c.cfg.wanted.sums)
      if (take_version(c, c.cfg.version_from(map, sum))) return true;
    return false;
  }
  std::vector<ge::shooter::MapRepo> sites = ge::shooter::read_map_repos(c.cfg.map_sources);
  if (sites.empty()) return false;
  c.sources_asked = true;
  ge::shooter::MapRepoOptions o;
  o.http.user_agent = c.cfg.web.user_agent;
  o.http.proxy = c.cfg.web.proxy;
  if (version || !c.cfg.wanted.sums.empty())
    o.accept = [path = c.models[1], told = told_of(c)](std::span<const uint8_t> bsp) {
      return sum_to_send(told, path, map_checksums(bsp)).has_value();
    };
  ge::shooter::map_repo_start(c.repo, std::move(sites), ".", map, o, c.now);
  c.source_version = version && c.repo.state == ge::shooter::MapRepoState::running;
  return c.repo.state == ge::shooter::MapRepoState::running;
}

void take_source_version(QwClientEnd& c, const ge::shooter::MapRepoFetch& done) {
  std::string why;
  std::vector<uint8_t> bytes;
  const bool got = c.models.size() >= 2 && ge::shooter::map_repo_map(done, &bytes, &why) &&
                   take_version(c, bytes);
  if (got)
    c.repo_said.push_back("Got the server's version of " + map_word(c.models[1]) + " from " +
                          ge::shooter::map_repo_page(done) + ".");
  else
    c.version_unfetched = true;
}

}  // namespace detail::qw_client

}  // namespace shooters_edge::net
