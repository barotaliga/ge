// A download told in words (games/shooters_edge/client/join/download_words.hpp): sizes and times,
// and a file's words from its first bytes to a guessed time left.
//
// ge:summary Tests: a download's words: sizes, times, share, time left and rate
// ge:keywords test download download_words readable_size time_left_words estimating
// ge:skill ui testing
#include "check.hpp"
#include "shooters_edge/client/join/download_words.hpp"

namespace client = shooters_edge::client;

TEST(sizes_and_times_read_in_whole_units) {
  CHECK(client::readable_size(1000) == "1000 bytes");
  CHECK(client::readable_size(1024) == "1024 bytes");
  CHECK(client::readable_size(5000) == "4 KB");
  CHECK(client::readable_size(1310720) == "1.25 MB");
  CHECK(client::readable_size(1059062) == "1.01 MB");
  CHECK(client::readable_size(2200000000LL) == "2.04 GB");
  CHECK(client::time_left_words(42) == "42 sec");
  CHECK(client::time_left_words(60) == "60 sec");
  CHECK(client::time_left_words(185) == "3 min 5 sec");
  CHECK(client::time_left_words(7800) == "2 hr 10 min");
}

TEST(a_download_is_told_once_enough_of_it_came) {
  client::JoinShown shown;
  shown.file = "level.pk3";
  shown.got = 2000;
  shown.for_s = 3;
  client::DownloadWords w = client::download_words(shown);  // under 4 KB, and no size told
  CHECK(w.file == "level.pk3" && w.left == "estimating");
  CHECK(w.copied == "(1 KB copied)" && w.rate.empty());
  shown.got = 40960;  // a pace, but nothing to measure it against
  w = client::download_words(shown);
  CHECK(w.left == "estimating" && w.rate == "13 KB/Sec");
  shown.size = 122880;
  shown.for_s = 0.9;  // not a whole second yet
  w = client::download_words(shown);
  CHECK(w.file == "level.pk3 (33%)" && w.copied == "(40 KB of 120 KB copied)");
  CHECK(w.left == "estimating" && w.rate.empty());
  shown.for_s = 2;  // 20 KB a second: 6 s for all, a third of it come
  w = client::download_words(shown);
  CHECK(w.left == "4 sec" && w.rate == "20 KB/Sec");
  shown.held = 30720;  // 30 KB of it kept from last time: the pace is what came since
  w = client::download_words(shown);
  CHECK(w.copied == "(40 KB of 120 KB copied)" && w.rate == "5 KB/Sec");
}
