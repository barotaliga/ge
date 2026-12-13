// A PICKED FOLDER KEPT OPEN ACROSS LAUNCHES. A store build runs sandboxed: the folder a player
// picks in the desktop's chooser (`pick_folder`, window.hpp) may be read in that run only. To read
// it again next launch, the right itself is kept, in the store's own form:
//
// - macOS from the Mac App Store, iOS and iPadOS: a security-scoped bookmark of the folder, opened
//   again at launch (CoreFoundation's bookmark calls; no Objective-C or Swift).
// - Android: the document tree's permission made persistable by the content resolver (JNI through
//   SDL's activity; no Kotlin or Java of our own).
// - Everywhere else (a desktop build outside a sandbox, Linux, Windows): no right is needed and
//   nothing is written; both calls answer at once.
//
// The rights are kept in one small text file the game names (`store`, under its `prefs_dir`):
// a line per folder, `<path>\t<bytes as hex>`, so a person can read which folders a game holds.
// A game calls `restore_folder_access` once at launch, before it looks for its content, and
// `keep_folder_access` each time the player picks a folder.
//
// ge:summary A picked folder's access kept across launches in sandboxed store builds (bookmarks)
// ge:keywords keep_folder_access restore_folder_access folder_access_needed security-scoped
// ge:keywords bookmark sandbox app-store ios ipados android persistable-uri-permission
// ge:keywords document-tree first-run game-folder content-folder pick_folder
// ge:skill platform
// ge:test tests/platform_folder_access_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ge::platform {

// Whether this build must keep a right to read a picked folder again (a sandboxed Mac, iOS and
// iPadOS, Android's content tree). False on a desktop outside a sandbox.
bool folder_access_needed(std::string_view path);

// Keeps the right to read `path` (a folder the player just picked) in `store`, replacing an older
// line for the same path. True at once, with nothing written, where no right is needed. False with
// `why` when the platform refused the right or the store could not be written.
bool keep_folder_access(std::string_view path, std::string_view store, std::string* why = nullptr);

// Opens every folder kept in `store` again for this run and answers their paths (a folder that
// moved answers where it is now, and its line is renewed). A folder that is gone, or whose right
// the platform no longer grants, is dropped from the store and named in `why`. Empty when there
// is no store yet (where no right is needed nothing is ever written, so there is none).
std::vector<std::string> restore_folder_access(std::string_view store, std::string* why = nullptr);

// Forgets `path`: its line leaves the store and the platform's right is let go. True when there
// was nothing to forget.
bool forget_folder_access(std::string_view path, std::string_view store,
                          std::string* why = nullptr);

// THE STORE'S TEXT, for the test: one kept folder, the path and the platform's grant bytes.
struct KeptFolder {
  std::string path;
  std::string grant;  // the bookmark's (or the URI's) bytes, opaque
};
std::string write_kept_folders(const std::vector<KeptFolder>& kept);
std::vector<KeptFolder> read_kept_folders(std::string_view text);

}  // namespace ge::platform
