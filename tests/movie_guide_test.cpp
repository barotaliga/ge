// The film maker's guide against the reader (consumer-skills/movie/SKILL.md, engine/movie/script).
//
// ge:summary Tests: every word a .ges file may have is in the guide, and its examples all read
// ge:keywords test movie guide skill consumer-skill words examples ges
// ge:skill movie
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "check.hpp"
#include "movie/plan.hpp"
#include "movie/practice.hpp"

namespace {

namespace mv = ge::movie;

std::string file(const std::filesystem::path& at) {
  std::ifstream in(at, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

bool letters(const std::string& s) {
  for (const char c : s)
    if (!std::isalpha(static_cast<unsigned char>(c)) && c != '_') return false;
  return !s.empty();
}

}  // namespace

// The words are read off the reader's own source, so one added there and not in the guide fails.
TEST(every_word_is_in_the_guide) {
  const std::string guide = mv::film_guide();
  std::set<std::string> known;
  std::string word;
  for (const char c : guide) {
    if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
      word += c;
    } else {
      known.insert(word);
      word.clear();
    }
  }
  int words = 0;
  for (const char* name : {"script.cpp", "script_blocks.cpp", "script_faces.cpp"}) {
    const std::string source =
        file(std::filesystem::path(GE_SOURCE_DIR) / "engine" / "movie" / name);
    CHECK(source.size() > 1000);
    for (const char* call : {"take(", "take2(", "kWays[]", "kTurns[]", "kColours[]", "kMoodWays{",
                             "kMoodLooks{", "kJointWords{", "kSizeWords{"}) {
      for (size_t at = source.find(call); at != source.npos; at = source.find(call, at + 1)) {
        const size_t end = source.find(call[0] == 'k' ? "};" : ")", at);
        for (size_t q = source.find('"', at); q < end; q = source.find('"', q + 1)) {
          const size_t close = source.find('"', q + 1);
          const std::string w = source.substr(q + 1, close - q - 1);
          q = close;
          if (!letters(w) || w == "color" || w == "colors" || w == "gray") continue;
          words++;
          CHECK_MSG(known.contains(w), "the film file's word \"" + w +
                                           "\" is not in consumer-skills/movie/SKILL.md; next: say "
                                           "there what it does, with an example");
        }
      }
    }
  }
  CHECK(words > 120);
}

TEST(every_example_reads) {
  const std::string guide = mv::film_guide();
  constexpr std::string_view kOpen = "\n```ges\n";
  int read = 0, planned = 0;
  for (size_t at = guide.find(kOpen); at != guide.npos; at = guide.find(kOpen, at + 1)) {
    const size_t from = at + kOpen.size();
    const std::string text = guide.substr(from, guide.find("\n```", from) + 1 - from);
    mv::Script s;
    std::vector<mv::Problem> problems;
    CHECK_MSG(mv::read_script(text, s, problems),
              "an example of the guide does not read:\n" + mv::problem_text(problems) + text);
    CHECK_MSG(problems.empty(), mv::problem_text(problems) + text);
    read++;
    // Those of the practice hall play there too.
    if (s.map != "hall" && s.map != "") continue;
    mv::Plan plan;
    CHECK_MSG(mv::make_plan(s, mv::practice_stage(), plan, problems),
              mv::problem_text(problems) + text);
    CHECK(plan.seconds > 3);
    planned++;
  }
  CHECK(read >= 6 && planned >= 5);
}
