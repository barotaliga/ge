// The search over a menu, defined: the pages walked breadth first from the root, each row's words
// folded once, every typed word weighed by the best place it is found, and the results ordered.
//
// ge:summary Menu search defined: the walk over the pages, folded words, weights, the order
// ge:keywords ui menu search search_menu fold rank weight walk breadth-first path
// ge:skill ui
// ge:test tests/ui_menu_search_test.cpp
#include "ui/menu_search.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace ge::ui {

namespace {

constexpr std::string_view kTab = "tab:";

// Letters lower case and digits kept, with the bytes of any other alphabet; the rest are marks.
bool counts(char c) {
  const auto u = static_cast<unsigned char>(c);
  return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u >= 0x80;
}
char low(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

// Text with its marks taken out, and where in it a word starts.
struct Folded {
  std::string text;
  std::vector<bool> starts;
};

Folded fold(std::string_view s) {
  Folded f;
  bool start = true;
  for (const char c : s) {
    if (!counts(c)) {
      start = true;
      continue;
    }
    f.text += low(c);
    f.starts.push_back(start);
    start = false;
  }
  return f;
}

// The words typed, folded, the empty ones gone.
std::vector<std::string> typed_words(std::string_view text) {
  std::vector<std::string> out;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find(' ', at), text.size());
    if (std::string w = fold(text.substr(at, end - at)).text; !w.empty())
      out.push_back(std::move(w));
    at = end + 1;
  }
  return out;
}

enum class Found : uint8_t { no, inside, word, first };

Found find_in(const Folded& in, std::string_view word) {
  Found best = Found::no;
  for (size_t at = in.text.find(word); at != std::string::npos; at = in.text.find(word, at + 1)) {
    if (at == 0) return Found::first;
    if (in.starts[at])
      best = Found::word;
    else if (best == Found::no && word.size() >= 3)
      best = Found::inside;
  }
  return best;
}

// How well one typed word fits a row; 0 when it is nowhere in it.
int weigh(std::string_view word, const Folded& name, const Folded& words, const Folded& values,
          const Folded& around) {
  const auto best = [&](const Folded& in, int first, int start, int inside) {
    switch (find_in(in, word)) {
      case Found::first:
        return first;
      case Found::word:
        return start;
      case Found::inside:
        return inside;
      default:
        return 0;
    }
  };
  return std::max({best(name, 100, 80, 40), best(words, 60, 60, 30), best(values, 20, 20, 10),
                   best(around, 5, 5, 2)});
}

struct Place {
  const Page* page;
  std::string path;
};

// Every page a player can reach, nearest first, each once.
std::vector<Place> walk(const Menu& menu) {
  std::vector<Place> places;
  if (menu.pages().empty()) return places;
  places.push_back({&menu.pages().front(), {}});
  for (size_t at = 0; at < places.size(); at++) {
    const Page& from = *places[at].page;
    for (const Item& it : from.items) {
      const bool tab = it.id.starts_with(kTab);
      const Page* to =
          menu.page(tab ? std::string_view(it.id).substr(kTab.size()) : std::string_view(it.opens));
      const auto known = [to](const Place& p) { return p.page == to; };
      if (to == nullptr || std::any_of(places.begin(), places.end(), known)) continue;
      const std::string& name = to->title.empty() ? it.text : to->title;
      std::string path = places[at].path;
      path.append(path.empty() ? "" : " > ").append(name);
      places.push_back({to, std::move(path)});
    }
  }
  return places;
}

}  // namespace

std::vector<MenuHit> search_menu(const Menu& menu, std::string_view text, size_t most) {
  const std::vector<std::string> typed = typed_words(text);
  if (typed.empty()) return {};
  const std::string all = fold(text).text;
  std::vector<std::pair<int, MenuHit>> found;
  for (const Place& place : walk(menu)) {
    if (!place.page->searched) continue;
    for (const Item& it : place.page->items) {
      if (it.kind == ItemKind::label || it.kind == ItemKind::back || it.id.starts_with(kTab))
        continue;
      std::string shown;
      for (const std::string& c : it.choices) shown.append(c).append(" ");
      const Folded name = fold(it.text), words = fold(it.words), values = fold(shown);
      const Folded around = fold(it.hint + " " + place.path);
      int sum = name.text == all ? 200 : 0;
      bool whole = true;
      for (const std::string& w : typed) {
        const int got = weigh(w, name, words, values, around);
        whole = whole && got > 0;
        sum += got;
      }
      if (whole) found.push_back({sum, {place.page->id, it.id, place.path}});
    }
  }
  std::stable_sort(found.begin(), found.end(),
                   [](const auto& a, const auto& b) { return a.first > b.first; });
  std::vector<MenuHit> out;
  for (size_t i = 0; i < found.size() && i < most; i++) out.push_back(std::move(found[i].second));
  return out;
}

}  // namespace ge::ui
