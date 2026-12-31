// What each language calls the keys (rtcw_language.hpp): a row a key, by the name a bind gives it.
// A key that is not here is called the same in all of them: its bind's name in capitals.
//
// ge:summary The keys' names in Return to Castle Wolfenstein's five languages, by bind name
// ge:keywords rtcw key-names rtcw_key_name keypad-names bind-name leertaste echap spacebar
// ge:skill ui classic
// ge:test tests/rtcw_language_test.cpp
#include <algorithm>
#include <array>

#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"

namespace shooters_edge::hud {

namespace {

struct KeyRow {
  std::string_view bind;
  std::string_view names[kRtcwLanguages];  // English, French, German, Italian, Spanish
};
// The letters past ASCII are the packs' own bytes.
constexpr KeyRow kKeys[] = {
    {"alt", {"ALT", "ALT", "ALT", "ALT", "ALT"}},
    {"backspace", {"BACKSPACE", "RETOUR", "R\334CKTASTE", "BACKSPACE", "RETROCESO"}},
    {"capslock", {"CAPSLOCK", "VERRMAJ", "FESTSTELLT", "BLOCMAIUSC", "BLOQ_MAY\xDAS"}},
    {"command", {"COMMAND", "COMMAND", "COMMAND", "COMMAND", "COMANDO"}},
    {"ctrl", {"CTRL", "CTRL", "STRG", "CTRL", "CTRL"}},
    {"del", {"DEL", "SUPPR", "ENTF", "CANC", "SUPR"}},
    {"down", {"DOWNARROW", "BAS", "PFEILT.UNTEN", "FRECCIAGI\xD9", "CURSOR_ABAJO"}},
    {"end", {"END", "FIN", "ENDE", "FINE", "FIN"}},
    {"enter", {"ENTER", "ENTREE", "EINGABETASTE", "INVIO", "INTRO"}},
    {"escape", {"ESCAPE", "ECHAP", "ESC", "ESC", "ESC"}},
    {"home", {"HOME", "ORIGINE", "POS1", "HOME", "INICIO"}},
    {"ins", {"INS", "INSER", "EINFG", "INS", "INSERT"}},
    {"left", {"LEFTARROW", "GAUCHE", "PFEILT.LINKS", "FRECCIASX", "CURSOR_IZQDA"}},
    {"mwheeldown", {"MWHEELDOWN", "MOLETTEBAS", "MRADUNTEN", "ROTELLAGI\xD9", "RUEDA_HACIA_ABAJO"}},
    {"mwheelup", {"MWHEELUP", "MOLETTEHT.", "MRADOBEN", "ROTELLASU", "RUEDA_HACIA_ARRIBA"}},
    {"pause", {"PAUSE", "PAUSE", "PAUSE", "PAUSA", "PAUSA"}},
    {"pgdn", {"PGDN", "PGBAS", "BILD-AB", "PAGGI\xD9", "AV_P\xC1G"}},
    {"pgup", {"PGUP", "PGHAUT", "BILD-AUF", "PAGGSU", "RE_P\xC1G"}},
    {"right", {"RIGHTARROW", "DROITE", "PFEILT.RECHTS", "FRECCIADX", "CURSOR_DERECHA"}},
    {"semicolon", {";", ";", ";", ";", ";"}},
    {"shift", {"SHIFT", "MAJ", "UMSCHALLT", "MAIUSC", "MAY\xDAS"}},
    {"space", {"SPACE", "ESPACE", "LEERTASTE", "SPAZIO", "BARRA_ESPACIAD"}},
    {"tab", {"TAB", "TAB", "TAB", "TAB", "TABULADOR"}},
    {"up", {"UPARROW", "HAUT", "PFEILT.AUF", "FRECCIASU", "CURSOR_ARRIBA"}},
};

// The keypad: a key's name between what the language sets round it, that of the same key elsewhere
// where there is one.
struct Round {
  std::string_view before, after;
};
constexpr std::array<Round, kRtcwLanguages> kKeypad = {
    {{"KP_", ""}, {"PN_", ""}, {"ZB_", ""}, {"TN_", ""}, {"", "(NUM)"}}};
constexpr KeyRow kKeypadKeys[] = {
    {"0", {"INS", "INSER", "EINFG", "INS", "INS"}},
    {"2", {{}, {}, {}, {}, "ABAJO"}},
    {"4", {{}, {}, {}, {}, "IZQUIERDA"}},
    {"6", {{}, {}, {}, "FRECCIA_DX", "DERECHA"}},
    {"8", {{}, {}, {}, {}, "ARRIBA"}},
    {"enter", {"ENTER", "ENTR", "ENTER", "INVIO", "INTRO"}},
    {"equals", {"EQUALS", "EQUALS", "EQUALS", "=", "INTRO"}},
    {"minus", {"MINUS", "MOINS", "MINUS", "-", "-"}},
    {"plus", {"PLUS", "PLUS", "PLUS", "+", "+"}},
    {"slash", {"SLASH", "SLASH", "SLASH", "/", "/"}},
    {"star", {"STAR", "*", "*", "*", "*"}},
};
// The digits' other use, as the keypad stands: 1 to 9 by rows from the lowest, and the point.
constexpr std::array<std::string_view, 10> kUnlocked = {"ins", "end",   "down", "pgdn", "left",
                                                        "",    "right", "home", "up",   "pgup"};
constexpr KeyRow kNumLock{"numlock",
                          {"KP_NUMLOCK", "PN_VERRNUM", "ZB_NUM", "TN_BLOCNUM", "BLOQ_NUM"}};

template <size_t N>
std::string_view row_name(const KeyRow (&rows)[N], std::string_view bind, size_t language) {
  for (const KeyRow& row : rows)
    if (row.bind == bind) return row.names[language];
  return {};
}

std::string keypad_name(std::string_view key, size_t language) {
  if (key == kNumLock.bind) return std::string(kNumLock.names[language]);
  std::string_view name = row_name(kKeypadKeys, key, language);
  if (name.empty() && key.size() == 1 && key[0] >= '0' && key[0] <= '9')
    name = row_name(kKeys, kUnlocked[size_t(key[0] - '0')], language);
  if (name.empty()) name = row_name(kKeys, key, language);
  if (name.empty()) name = key;
  std::string out(kKeypad[language].before);
  return out.append(name).append(kKeypad[language].after);
}

}  // namespace

std::string rtcw_key_name(std::string_view bind, int32_t language) {
  constexpr std::string_view kKeypadBind = "kp_", kMouse = "mouse";
  const auto spoken = size_t(std::clamp<int32_t>(language, kRtcwEnglish, kRtcwLanguages - 1));
  if (bind.starts_with(kKeypadBind)) return keypad_name(bind.substr(kKeypadBind.size()), spoken);
  if (bind.starts_with(kMouse)) {
    constexpr std::array<std::string_view, kRtcwLanguages> kMice = {"MOUSE", "SOURIS", "MAUS",
                                                                    "MOUSE", "RAT\xD3N"};
    return std::string(kMice[spoken]).append(bind.substr(kMouse.size()));
  }
  if (const std::string_view name = row_name(kKeys, bind, spoken); !name.empty())
    return std::string(name);
  std::string out(bind);
  for (char& c : out)
    if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
  return out;
}

std::string rtcw_key_name(std::string_view bind) { return rtcw_key_name(bind, rtcw_language()); }

std::string rtcw_key_names(std::span<const std::string> binds) {
  if (binds.empty()) return {};
  std::string out = rtcw_key_name(binds[0]);
  if (binds.size() > 1) out.append(rtcw_say(" or ")).append(rtcw_key_name(binds[1]));
  return out;
}

}  // namespace shooters_edge::hud
