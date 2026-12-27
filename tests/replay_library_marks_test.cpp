// engine/replay/library_marks.hpp: which recording a mark belongs to, the file read back, mended by
// hand, damaged, shared by two programs, and what the search and the orders make of the marks.
//
// ge:summary Test: recordings' marks: kept, moved, damaged lines, unknown members, search, orders
// ge:keywords test marks favourite tags note watched demo search json-lines
// ge:skill testing replay
#include "replay/library_marks.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>

#include "check.hpp"
#include "replay/library_search.hpp"
#include "temp_dir.hpp"

namespace {

using namespace ge::replay;
namespace fs = std::filesystem;

RecordingFacts demo(std::string name, std::string map = "", int64_t start_s = 0) {
  RecordingFacts f;
  f.name = std::move(name);
  f.path = "/somewhere/" + f.name;
  f.map = std::move(map);
  f.start_s = start_s;
  return f;
}

void favourite(RecordingMark& m) { m.favourite = true; }

struct Folder {
  fs::path dir = fs::temp_directory_path() / "ge library marks";
  fs::path file = dir / "in here" / "recordings.marks";
  Folder() { ge::test::clear_dir(dir); }
  ~Folder() { ge::test::clear_dir(dir); }
  std::string text() const {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
  }
  void put(const std::string& text) const {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
  }
};

TEST(a_mark_is_the_recordings_wherever_it_lies) {
  RecordingMarks marks;
  const uint64_t before = marks.number();
  CHECK(marks.change(demo("final.rec", "keep", 1000), favourite));
  CHECK(marks.number() != before);
  CHECK(marks.find(demo("final.rec.gz", "keep", 1000)) != nullptr);
  CHECK(marks.find(demo("final.rec")) != nullptr);  // not read yet
  CHECK(marks.find(demo("final.rec", "keep", 2000)) == nullptr);
  CHECK(marks.find(demo("final.rec", "yard", 1000)) == nullptr);
  CHECK(marks.find(demo("final.other", "keep", 1000)) == nullptr);
  // Another of the same name has a mark of its own; none left empty.
  marks.change(demo("final.rec", "yard", 3000), [](RecordingMark& m) { m.note = "x"; });
  CHECK(marks.find(demo("final.rec", "keep", 1000))->note.empty());
  marks.change(demo("final.rec", "yard", 3000), [](RecordingMark& m) { m.note.clear(); });
  CHECK(marks.find(demo("final.rec", "yard", 3000)) == nullptr);
}

TEST(what_is_kept_is_read_back) {
  const Folder at;
  RecordingMarks marks;
  marks.set_file(at.file);
  CHECK(marks.trouble().empty());
  marks.change(demo("a.rec", "keep", 1000), [](RecordingMark& m) {
    m.favourite = true;
    m.tags = {"Cup \"9\"", "åtta"};
    m.note = "two\nlines";
    m.watched_ms = 61000;
    m.seen_s = 1800000000;
    m.finished = true;
  });
  RecordingMarks again;
  again.set_file(at.file);
  const RecordingMark* m = again.find(demo("a.rec", "keep", 1000));
  CHECK(m != nullptr);
  CHECK(m->favourite && m->finished && m->watched_ms == 61000 && m->seen_s == 1800000000);
  CHECK(m->tags.size() == 2 && m->tags[0] == "Cup \"9\"" && m->plain_tags == "cup \"9\"\natta\n");
  CHECK(m->note == "two\nlines" && m->plain_note == "two lines");
}

TEST(a_damaged_line_and_a_later_versions_members_stay) {
  const Folder at;
  at.put(
      "{\"file\":\"a.rec\",\"favourite\":true,\"stars\":[1,{\"x\":\"}\"}],\"why\":\"b, "
      "\\\"c\\\"\"}\r\n"
      "{\"file\":\"b.rec\",\"favour\n"
      "\n"
      "{\"file\":\"c.rec\",\"note\":\"kept\"}");
  RecordingMarks marks;
  marks.set_file(at.file);
  CHECK_MSG(marks.trouble().starts_with("Line 2 of "), marks.trouble());
  CHECK(marks.find(demo("a.rec"))->favourite && marks.find(demo("c.rec"))->note == "kept");
  marks.change(demo("a.rec", "keep"), [](RecordingMark& m) { m.favourite = false; });
  CHECK_MSG(at.text() ==
                "{\"file\":\"a.rec\",\"map\":\"keep\",\"stars\":[1,{\"x\":\"}\"}],\"why\":\"b, "
                "\\\"c\\\"\"}\n"
                "{\"file\":\"c.rec\",\"note\":\"kept\"}\n"
                "{\"file\":\"b.rec\",\"favour\n",
            at.text());
}

TEST(two_programs_share_the_file) {
  const Folder at;
  RecordingMarks one, two;
  one.set_file(at.file);
  two.set_file(at.file);
  one.change(demo("a.rec"), favourite);
  two.change(demo("b.rec"), favourite);
  one.change(demo("c.rec"), favourite);
  CHECK(one.find(demo("b.rec")) != nullptr && one.find(demo("a.rec")) != nullptr);
}

TEST(a_file_that_cannot_be_written_is_said) {
  const Folder at;
  fs::create_directories(at.dir);
  std::ofstream(at.dir / "in here") << "a file where the folder should be";
  RecordingMarks marks;
  marks.set_file(at.file);
  CHECK(!marks.change(demo("a.rec"), favourite));
  CHECK(!marks.trouble().empty());
  CHECK(marks.find(demo("a.rec")) != nullptr);
}

TEST(tags_as_typed) {
  std::vector<std::string> tags = {"Cup"};
  change_tags(tags, {"cup", "final", "-", "final"});
  CHECK((tags == std::vector<std::string>{"Cup", "final"}));
  change_tags(tags, {"-CUP", "-nothing"});
  CHECK((tags == std::vector<std::string>{"final"}));
}

TEST(the_search_and_the_orders_know_them) {
  std::vector<RecordingRef> refs;
  for (int64_t i = 0; i < 4; i++)
    refs.push_back(make_recording(
        demo(std::string(1, static_cast<char>('a' + i)) + ".rec", "keep", 86400 * (i + 1)), {}, 0));
  const auto rows = make_rows(std::move(refs), 1);
  RecordingMarks marks;
  const auto found = [&](std::string_view words, int order = kByDate) {
    std::string out;
    for (const RecordingHit& h : search_recordings(*rows, words, order, 100, &marks))
      out += (*rows)[h.row].name[0];
    return out;
  };
  CHECK(found("is:new") == "abcd" && found("is:favourite").empty());
  CHECK(found("", -kBySeen) == "dcba");
  marks.change((*rows)[0], [](RecordingMark& m) {
    m.favourite = true;
    m.tags = {"Grand Final"};
  });
  marks.change((*rows)[1], [](RecordingMark& m) {
    m.note = "Åsa's rocket";
    m.watched_ms = 5;
    m.seen_s = 2000;
  });
  marks.change((*rows)[2], [](RecordingMark& m) {
    m.watched_ms = 9;
    m.seen_s = 3000;
    m.finished = true;
  });
  CHECK(found("final") == "a" && found("tag:grand") == "a" && found("note:grand").empty());
  CHECK(found("asa rocket") == "b" && found("-note:rocket") == "acd");
  CHECK(found("is:fav") == "a" && found("-is:favourite") == "bcd");
  CHECK(found("is:new") == "ad" && found("is:started") == "b" && found("is:watched") == "c");
  CHECK(found("is:wat") == "abcd");  // half typed
  CHECK(found("", -kBySeen) == "cbda");
  CHECK(found("", -kByFavourite) == "adcb");
  const auto hits = search_recordings(*rows, "final is:fav", kByDate, 100, &marks);
  CHECK(hits.size() == 1 && hits[0].in(kFieldTags) && hits[0].in(kFieldMark));
}

}  // namespace
