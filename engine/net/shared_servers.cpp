// The servers folder (shared_servers.hpp): its files read and written, and `shared` put in words.
//
// ge:summary The shared servers folder's files read, written, and named in a masters setting
// ge:keywords net shared-servers servers-folder masters read write expand shared
// ge:skill net
// ge:test tests/net_shared_servers_test.cpp
#include "net/shared_servers.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <system_error>

#include "net/master.hpp"

namespace ge::net {

namespace fs = std::filesystem;

namespace {

constexpr SharedKind kKinds[] = {SharedKind::master, SharedKind::hub, SharedKind::rendezvous};
constexpr size_t kMostBytes = 4096;  // a file of a few lines; anything longer is something else

const char* folder_of(SharedKind k) {
  switch (k) {
    case SharedKind::master:
      return "masters";
    case SharedKind::hub:
      return "hubs";
    case SharedKind::rendezvous:
      break;
  }
  return "rendezvous";
}

std::vector<std::string_view> words_of(std::string_view text) {
  std::vector<std::string_view> out;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find_first_of(" ,\t", at), text.size());
    if (end > at) out.push_back(text.substr(at, end - at));
    at = end + 1;
  }
  return out;
}

// A line without its comment: `//` at its start or after a space, so an address may hold one.
std::string_view uncommented(std::string_view line) {
  for (size_t at = line.find("//"); at != std::string_view::npos; at = line.find("//", at + 2))
    if (at == 0 || line[at - 1] == ' ' || line[at - 1] == '\t') return line.substr(0, at);
  return line;
}

std::string_view trimmed(std::string_view s) {
  const size_t a = s.find_first_not_of(" \t\r");
  if (a == std::string_view::npos) return {};
  s = s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
  if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);
  return s;
}

bool on_or_off(std::string_view v, bool& out) {
  if (v != "0" && v != "1") return false;
  out = v == "1";
  return true;
}

// A file name off an address: its host in lower case, anything odd a dash.
std::string name_from(std::string_view address) {
  if (const size_t scheme = address.find("://"); scheme != std::string_view::npos)
    address.remove_prefix(scheme + 3);
  std::string out;
  for (const char c : address.substr(0, address.find_first_of(":/"))) {
    const auto u = static_cast<unsigned char>(c);
    const bool plain = std::isalnum(u) != 0 || c == '.' || c == '-' || c == '_';
    out += plain ? static_cast<char>(std::tolower(u)) : '-';
  }
  while (!out.empty() && out.front() == '.') out.erase(out.begin());
  return out.empty() ? "server" : out;
}

// Host names have no case.
bool same_address(std::string_view a, std::string_view b) {
  return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) {
    return std::tolower(static_cast<unsigned char>(x)) ==
           std::tolower(static_cast<unsigned char>(y));
  });
}

bool plain_name(std::string_view name) {
  return !name.empty() && name.front() != '.' &&
         name.find_first_of("/\\:*?\"<>|") == std::string_view::npos;
}

}  // namespace

fs::path shared_servers_folder(std::string_view data_folder) {
  return data_folder.empty() ? fs::path() : fs::path(data_folder) / "servers";
}

bool read_shared_server(std::string_view text, SharedServer& out, std::string& error) {
  int number = 0;
  while (!text.empty()) {
    const size_t end = std::min(text.find('\n'), text.size());
    const std::string_view line = trimmed(uncommented(text.substr(0, end)));
    text.remove_prefix(std::min(end + 1, text.size()));
    number++;
    if (line.empty()) continue;
    const size_t gap = std::min(line.find_first_of(" \t"), line.size());
    const std::string_view key = line.substr(0, gap), value = trimmed(line.substr(gap));
    bool ok = true;
    if (key == "address") {
      ok = !value.empty() && value.find_first_of(" ,\t") == std::string_view::npos;
      if (ok) out.address = value;
    } else if (key == "game") {
      out.game = value;
    } else if (key == "type") {
      ok = value == "game" || value == "community";
      out.community = value == "community";
    } else if (key == "announce") {
      ok = on_or_off(value, out.announce);
    } else if (key == "ask") {
      ok = on_or_off(value, out.ask);
    } else {
      ok = false;
    }
    if (!ok) {
      error = "line " + std::to_string(number) + " does not read: '" + std::string(line) +
              "'; next: write address host:port, game <id>, type game or community, ask 0 or 1, "
              "announce 0 or 1";
      return false;
    }
  }
  if (!out.address.empty()) {
    // The engine's masters have one port of their own; a game's differ, so its file says which.
    const bool web = out.address.find("://") != std::string::npos;
    if (out.kind != SharedKind::master || out.community || web ||
        out.address.find(':') != std::string::npos)
      return true;
    error = "its address has no port; next: write host:port, such as " + out.address + ":27000";
    return false;
  }
  error = "it names no address; next: add the line `address host:port`";
  return false;
}

std::string shared_server_text(const SharedServer& s) {
  std::string out;
  switch (s.kind) {
    case SharedKind::master:
      out = "// A master: the game, its servers and the hub read this file when they start.\n";
      break;
    case SharedKind::hub:
      out = "// A hub JOIN A GAME asks who plays where.\n";
      break;
    case SharedKind::rendezvous:
      out = "// A rendezvous: matches behind home routers are found and reached through it.\n";
      break;
  }
  out += "address " + s.address + "\n";
  if (!s.ask) out += "ask 0  // switched off; take this line out to ask it again\n";
  if (s.kind != SharedKind::master) return out;
  out += "game \"" + s.game + "\"  // the game it lists; \"\" any\n";
  out += std::string("type ") + (s.community ? "community" : "game") +
         "  // game: the game's own kind of master; community: one our servers can report to\n";
  out += std::string("announce ") + (s.announce ? "1" : "0") +
         "  // 1: the servers you run are listed there\n";
  return out;
}

SharedServers read_shared_servers(const fs::path& folder, std::span<const ShippedServer> shipped) {
  SharedServers out;
  for (const SharedKind kind : kKinds) {
    if (folder.empty()) break;
    std::error_code ec;
    std::vector<fs::path> files;
    for (fs::directory_iterator it(folder / folder_of(kind), ec), end; !ec && it != end;
         it.increment(ec)) {
      std::error_code not_file;
      if (it->path().extension() == ".cfg" && it->is_regular_file(not_file))
        files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());
    for (const fs::path& file : files) {
      SharedServer s;
      s.kind = kind;
      s.name = file.stem().string();
      s.file = file;
      std::string text(kMostBytes + 1, '\0'), error;
      std::ifstream in(file, std::ios::binary);
      in.read(text.data(), static_cast<std::streamsize>(text.size()));
      text.resize(static_cast<size_t>(std::max<std::streamsize>(in.gcount(), 0)));
      if (text.size() > kMostBytes) error = "it is too long to be a server's file";
      if (error.empty() && read_shared_server(text, s, error))
        out.all.push_back(std::move(s));
      else
        out.problems.push_back(file.string() + " is left out: " + error);
    }
  }
  const size_t files = out.all.size();
  for (const ShippedServer& g : shipped) {
    bool replaced = false;
    for (size_t i = 0; i < files && !replaced; i++) {
      const SharedServer& o = out.all[i];
      replaced = o.kind == g.kind && o.community == g.community &&
                 (o.game.empty() || o.game == g.game) &&
                 (o.name == g.name || same_address(o.address, g.address));
    }
    if (replaced) continue;
    SharedServer s;
    s.kind = g.kind;
    s.name = g.name;
    s.address = g.address;
    s.game = g.game;
    s.community = g.community;
    s.shipped = true;
    out.all.push_back(std::move(s));
  }
  return out;
}

bool write_shared_server(const fs::path& folder, SharedServer& s, std::string& error) {
  if (folder.empty()) {
    error = "there is no data folder to keep it in";
    return false;
  }
  if (s.address.empty() || s.address.find_first_of(" ,\t\r\n") != std::string::npos) {
    error = "'" + s.address + "' is not one address; next: write host:port";
    return false;
  }
  if (!s.name.empty() && !plain_name(s.name)) {
    error = "'" + s.name + "' does not make a file name; next: use letters, digits and dashes";
    return false;
  }
  const SharedServers now = read_shared_servers(folder);
  const fs::path dir = folder / folder_of(s.kind);
  const auto taken = [&](const std::string& name) {
    std::error_code ec;
    return fs::exists(dir / (name + ".cfg"), ec);
  };
  for (const SharedServer& o : now.all)
    if (o.kind == s.kind && same_address(o.address, s.address) && o.community == s.community &&
        (s.name.empty() || s.name == o.name) && (o.game.empty() || o.game == s.game) &&
        (o.announce || !s.announce)) {
      s.name = o.name;
      s.file = o.file;
      if (o.ask == s.ask) return true;
      break;  // its file written again, switched on or off
    }
  if (s.name.empty()) {
    const std::string base = name_from(s.address);
    s.name = base;
    for (int n = 2; taken(s.name); n++) s.name = base + "-" + std::to_string(n);
  }
  std::error_code ec;
  fs::create_directories(dir, ec);
  s.file = dir / (s.name + ".cfg");
  std::ofstream file(s.file, std::ios::binary | std::ios::trunc);
  file << shared_server_text(s);
  file.close();
  if (file) return true;
  error = "cannot write " + s.file.string() + "; next: check that the folder can be written";
  return false;
}

std::vector<std::string> shared_addresses(const SharedServers& s, const SharedWant& want) {
  std::vector<std::string> out;
  for (const SharedServer& o : s.all) {
    if (o.kind != want.kind || !o.ask) continue;
    if (!want.game.empty() && !o.game.empty() && o.game != want.game) continue;
    if (o.kind == SharedKind::master && o.community != want.community) continue;
    if (want.announce && !o.announce) continue;
    if (std::find(out.begin(), out.end(), o.address) == out.end()) out.push_back(o.address);
  }
  return out;
}

bool names_shared(std::string_view setting) {
  const std::vector<std::string_view> words = words_of(setting);
  return std::find(words.begin(), words.end(), kSharedWord) != words.end();
}

std::string expand_shared(std::string_view setting, const std::vector<std::string>& folder_words) {
  std::string out;
  const auto add = [&](std::string_view word) {
    if (!out.empty()) out += ' ';
    out += word;
  };
  for (const std::string_view word : words_of(setting)) {
    if (word != kSharedWord) {
      add(word);
      continue;
    }
    for (const std::string& shared : folder_words) add(shared);
  }
  return out;
}

bool master_addresses(std::string_view setting, const std::vector<std::string>& folder_words,
                      std::vector<Address>& out, std::vector<std::string>& said,
                      std::string& error) {
  out.clear();
  const auto keep = [&](const std::vector<Address>& got) {
    for (const Address& a : got)
      if (std::find(out.begin(), out.end(), a) == out.end()) out.push_back(a);
  };
  std::vector<Address> one;
  for (const std::string_view word : words_of(setting)) {
    if (word != kSharedWord) {
      if (!master_list(word, one, error)) return false;
      keep(one);
      continue;
    }
    for (const std::string& shared : folder_words) {
      std::string why;
      if (master_list(shared, one, why))
        keep(one);
      else
        said.push_back("a master of the servers folder is left out: " + why);
    }
  }
  return true;
}

}  // namespace ge::net
