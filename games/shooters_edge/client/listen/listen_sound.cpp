// The window's own game heard (listen_sound.hpp).
//
// ge:summary ListenHearing's run: the listen's sounds as a demo frame's, played
// ge:keywords listen-sound listen-hearing sound static-sound
// ge:skill audio shooter
#include "shooters_edge/client/listen/listen_sound.hpp"

namespace shooters_edge::client {

ListenHearing::ListenHearing(ge::audio::Synth& synth, float volume, const bool* enhanced)
    : synth_(synth), volume_(volume), enhanced_(enhanced) {}

void ListenHearing::frame(Listen& l, const SearchPath& files, float dt, std::string_view heard,
                          size_t theirs, size_t things) {
  retired_.prune();
  if (l.server == nullptr || !l.map) {  // no game: what played of the last one stopped
    l.sounds.clear();
    l.voices.clear();
    stop();
    return;
  }
  const sv::RulesCommon& s = *l.server;
  DemoState& st = state_;
  st.format = DemoFormat::single;  // the entities by number, the player among them
  // The server's own entities where they are now: what a sound rides.
  st.entities.resize(s.sv.edicts.size());
  for (size_t i = 0; i < s.sv.edicts.size(); i++) {
    const sh::Edict& e = s.sv.edicts[i];
    st.entities[i].present = !e.free;
    st.entities[i].origin = e.origin;
  }
  // Each player's model ("male/grunt": its `skin`), whose folder its own sounds come from.
  for (size_t i = 0; i < st.looks.size() && i < std::size(s.world.clients); i++) {
    std::string_view skin;
    if (s.world.clients[i].active)
      for (const auto& [k, v] : s.world.clients[i].userinfo)
        if (k == "skin") skin = v;
    if (st.looks[i] != skin) st.looks[i] = skin;
  }
  const PlayerState me = player_state(l);
  st.eye = me.origin + me.view_ofs;
  st.angles = l.view;
  if (!sounds_ || files_ != &files) {
    retired_.retire(std::move(sounds_));  // kept until its voices have faded
    sounds_ = std::make_unique<DemoSounds>(synth_, files, volume_);
    sounds_->enhance_from(enhanced_);
    sounds_->switches_from(q2_);
    sounds_->own_from(own_things_);
    files_ = &files;
    entries_ = -1;
  }
  sounds_->hear_as(heard, theirs, things);
  // A new map, or more precached. A game left and another begun count their maps from the start
  // again, so the count alone would take the new game's first map for the old one's.
  const bool moved = l.entries != entries_ || l.map != map_;
  if (moved || s.sounds.size() != names_) {
    st.sounds = s.sounds;
    names_ = s.sounds.size();
    if (moved) st.static_sounds.clear();
    entries_ = l.entries;
    map_ = l.map;
    sounds_->level(st, l.map->from_file ? &l.map->bsp.map : nullptr);
  }
  if (st.static_sounds.size() != l.static_sounds.size()) st.static_sounds = l.static_sounds;
  sounds_->frame(st, l.sounds, {}, me.entity, dt);
  l.sounds.clear();
  if (!l.voices.empty()) {
    if (!voices_) {
      voices_ = std::make_unique<DemoVoices>(synth_);
      voices_->hear_at(voice_volume_, voice_most_s_);
    }
    for (const DemoVoice& v : l.voices) voices_->play(v);
    l.voices.clear();
  }
}

void ListenHearing::stop() {
  retired_.retire(std::move(sounds_));  // silenced, freed once its voices have faded
  voices_.reset();
  files_ = nullptr;
  entries_ = -1;
  names_ = 0;
  map_.reset();
  state_ = DemoState{};
}

}  // namespace shooters_edge::client
