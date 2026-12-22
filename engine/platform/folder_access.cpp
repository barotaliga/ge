// ge:summary A picked folder's access kept across launches: the store and each platform's grant
// ge:keywords keep_folder_access restore_folder_access security-scoped bookmark cfurl
// ge:keywords persistable-uri-permission jni content-resolver sandbox
// ge:skill platform
// ge:test tests/platform_folder_access_test.cpp
#include "platform/folder_access.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <TargetConditionals.h>
#elif defined(__ANDROID__)
#include <SDL3/SDL_system.h>
#include <jni.h>
#endif

namespace ge::platform {

namespace {

// ---- each platform's grant: made from a picked path, opened at launch, let go ---------------

#if defined(__APPLE__)

std::string cf_text(CFStringRef s) {
  if (s == nullptr) return {};
  char buf[512];
  if (!CFStringGetCString(s, buf, sizeof buf, kCFStringEncodingUTF8)) return {};
  return buf;
}

std::string cf_error(CFErrorRef err) {
  if (err == nullptr) return "no reason given";
  CFStringRef text = CFErrorCopyDescription(err);
  std::string out = cf_text(text);
  if (text != nullptr) CFRelease(text);
  CFRelease(err);
  return out.empty() ? "no reason given" : out;
}

bool needed_here(std::string_view) {
#if TARGET_OS_OSX
  // The App Sandbox names the app's container in the environment; a build outside it reads any
  // folder the user can.
  return std::getenv("APP_SANDBOX_CONTAINER_ID") != nullptr;
#else
  return true;  // iOS and iPadOS: every app is sandboxed
#endif
}

CFURLRef resolve(const std::string& grant, bool* stale, std::string* why) {
  CFDataRef data = CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(grant.data()),
                                static_cast<CFIndex>(grant.size()));
  CFURLBookmarkResolutionOptions options = 0;
#if TARGET_OS_OSX
  options = kCFURLBookmarkResolutionWithSecurityScope;
#endif
  Boolean was_stale = false;
  CFErrorRef err = nullptr;
  CFURLRef url = CFURLCreateByResolvingBookmarkData(nullptr, data, options, nullptr, nullptr,
                                                    &was_stale, &err);
  CFRelease(data);
  if (url == nullptr) {
    *why = cf_error(err);
    return nullptr;
  }
  *stale = was_stale;
  return url;
}

bool make_grant(std::string_view path, std::string* grant, std::string* why) {
  const std::string p(path);
  CFURLRef url = CFURLCreateFromFileSystemRepresentation(
      nullptr, reinterpret_cast<const UInt8*>(p.data()), static_cast<CFIndex>(p.size()), true);
  if (url == nullptr) {
    *why = "the path is not a file URL";
    return false;
  }
  CFURLBookmarkCreationOptions options = 0;
#if TARGET_OS_OSX
  options = kCFURLBookmarkCreationWithSecurityScope;
#endif
  CFErrorRef err = nullptr;
  CFDataRef data = CFURLCreateBookmarkData(nullptr, url, options, nullptr, nullptr, &err);
  CFRelease(url);
  if (data == nullptr) {
    *why = "the system would not make a bookmark of it (" + cf_error(err) + ")";
    return false;
  }
  grant->assign(reinterpret_cast<const char*>(CFDataGetBytePtr(data)),
                static_cast<size_t>(CFDataGetLength(data)));
  CFRelease(data);
  return true;
}

bool open_grant(const std::string& grant, std::string* path, bool* renew, std::string* why) {
  std::string reason;
  CFURLRef url = resolve(grant, renew, &reason);
  if (url == nullptr) {
    *why = "its bookmark no longer resolves (" + reason + ")";
    return false;
  }
  // Held for the rest of the run: the folder is the game's content.
  const bool open = CFURLStartAccessingSecurityScopedResource(url);
  UInt8 buf[4096];
  const bool named = CFURLGetFileSystemRepresentation(url, true, buf, sizeof buf);
  CFRelease(url);
  if (!named) {
    *why = "its bookmark resolves to no path";
    return false;
  }
  *path = reinterpret_cast<const char*>(buf);
#if TARGET_OS_OSX
  if (!open) {
    *why = "the sandbox refused to open it again";
    return false;
  }
#else
  (void)open;  // a folder inside the app's own container needs no scope and answers false
#endif
  return true;
}

void let_go(const std::string& grant) {
  bool stale = false;
  std::string why;
  CFURLRef url = resolve(grant, &stale, &why);
  if (url == nullptr) return;
  CFURLStopAccessingSecurityScopedResource(url);
  CFRelease(url);
}

#elif defined(__ANDROID__)

bool needed_here(std::string_view path) { return path.rfind("content://", 0) == 0; }

// takePersistableUriPermission / releasePersistableUriPermission on the activity's resolver,
// for read and write (Intent.FLAG_GRANT_READ_URI_PERMISSION | FLAG_GRANT_WRITE_URI_PERMISSION).
bool resolver_call(const char* method, std::string_view path, std::string* why) {
  auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
  auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
  if (env == nullptr || activity == nullptr) {
    *why = "the app's activity is not up";
    return false;
  }
  const std::string p(path);
  jclass uri_class = env->FindClass("android/net/Uri");
  jmethodID parse =
      env->GetStaticMethodID(uri_class, "parse", "(Ljava/lang/String;)Landroid/net/Uri;");
  jstring text = env->NewStringUTF(p.c_str());
  jobject uri = env->CallStaticObjectMethod(uri_class, parse, text);
  jclass activity_class = env->GetObjectClass(activity);
  jmethodID get_resolver =
      env->GetMethodID(activity_class, "getContentResolver", "()Landroid/content/ContentResolver;");
  jobject resolver = env->CallObjectMethod(activity, get_resolver);
  jclass resolver_class = env->GetObjectClass(resolver);
  jmethodID call = env->GetMethodID(resolver_class, method, "(Landroid/net/Uri;I)V");
  constexpr jint kReadWrite = 0x1 | 0x2;
  env->CallVoidMethod(resolver, call, uri, kReadWrite);
  const bool failed = env->ExceptionCheck();
  if (failed) env->ExceptionClear();
  env->DeleteLocalRef(resolver_class);
  env->DeleteLocalRef(resolver);
  env->DeleteLocalRef(activity_class);
  env->DeleteLocalRef(uri);
  env->DeleteLocalRef(text);
  env->DeleteLocalRef(uri_class);
  env->DeleteLocalRef(activity);
  if (failed) *why = std::string("the content resolver refused ") + method;
  return !failed;
}

bool make_grant(std::string_view path, std::string* grant, std::string* why) {
  if (!resolver_call("takePersistableUriPermission", path, why)) return false;
  *grant = std::string(path);  // the permission is the system's; the URI is all we keep
  return true;
}

bool open_grant(const std::string& grant, std::string* path, bool* renew, std::string*) {
  *path = grant;  // a persisted permission holds until it is released or the app is removed
  *renew = false;
  return true;
}

void let_go(const std::string& grant) {
  std::string why;
  resolver_call("releasePersistableUriPermission", grant, &why);
}

#else

bool needed_here(std::string_view) { return false; }
bool make_grant(std::string_view, std::string*, std::string*) { return true; }
bool open_grant(const std::string&, std::string*, bool*, std::string*) { return true; }
void let_go(const std::string&) {}

#endif

// ---- the store file --------------------------------------------------------------------------

constexpr char kHex[] = "0123456789abcdef";

std::vector<KeptFolder> load(std::string_view store) {
  std::ifstream in{std::string(store), std::ios::binary};
  if (!in) return {};
  std::ostringstream text;
  text << in.rdbuf();
  return read_kept_folders(text.str());
}

bool save(std::string_view store, const std::vector<KeptFolder>& kept, std::string* why) {
  const std::string path(store);
  const std::string temp = path + ".tmp";
  {
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << write_kept_folders(kept);
    out.close();  // a full disk may show only here
    if (!out) {
      if (why != nullptr) *why = "could not write " + temp + "; check that its folder exists";
      return false;
    }
  }
  // std::filesystem::rename replaces an existing store on Windows too (std::rename refuses there).
  std::error_code err;
  std::filesystem::rename(temp, path, err);
  if (err) {
    if (why != nullptr) *why = "could not replace " + path + " with " + temp;
    return false;
  }
  return true;
}

void put_why(std::string* why, const std::string& line) {
  if (why == nullptr) return;
  if (!why->empty()) *why += "; ";
  *why += line;
}

}  // namespace

std::string write_kept_folders(const std::vector<KeptFolder>& kept) {
  std::string out;
  for (const KeptFolder& k : kept) {
    out += k.path;
    out += '\t';
    for (const char c : k.grant) {
      const auto b = static_cast<unsigned char>(c);
      out += kHex[b >> 4];
      out += kHex[b & 15];
    }
    out += '\n';
  }
  return out;
}

std::vector<KeptFolder> read_kept_folders(std::string_view text) {
  std::vector<KeptFolder> kept;
  while (!text.empty()) {
    const size_t end = text.find('\n');
    std::string_view line = text.substr(0, end);
    text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    const size_t tab = line.find('\t');
    if (tab == std::string_view::npos || tab == 0) continue;  // not a kept folder's line
    const std::string_view hex = line.substr(tab + 1);
    if (hex.size() % 2 != 0) continue;
    KeptFolder k{std::string(line.substr(0, tab)), {}};
    bool good = true;
    // Two hex digits a byte; from_chars takes either case and stops at anything else.
    for (const char* at = hex.data(); good && at < hex.data() + hex.size(); at += 2) {
      unsigned byte = 0;
      const auto [stop, err] = std::from_chars(at, at + 2, byte, 16);
      good = err == std::errc{} && stop == at + 2;
      k.grant.push_back(static_cast<char>(byte));
    }
    if (good) kept.push_back(std::move(k));
  }
  return kept;
}

bool folder_access_needed(std::string_view path) { return needed_here(path); }

bool keep_folder_access(std::string_view path, std::string_view store, std::string* why) {
  if (!needed_here(path)) return true;
  if (path.find_first_of("\t\n") != std::string_view::npos) {
    if (why != nullptr) *why = "a folder whose name holds a tab or a line break cannot be kept";
    return false;
  }
  std::string grant, reason;
  if (!make_grant(path, &grant, &reason)) {
    if (why != nullptr) *why = std::string(path) + ": " + reason;
    return false;
  }
  std::vector<KeptFolder> kept = load(store);
  std::erase_if(kept, [&](const KeptFolder& k) { return k.path == path; });
  kept.push_back({std::string(path), std::move(grant)});
  return save(store, kept, why);
}

std::vector<std::string> restore_folder_access(std::string_view store, std::string* why) {
  std::vector<std::string> paths;
  std::vector<KeptFolder> kept = load(store);
  if (kept.empty()) return paths;
  bool changed = false;
  std::vector<KeptFolder> still;
  for (KeptFolder& k : kept) {
    if (!needed_here(k.path)) {  // this build reads it freely (out of a sandbox): as it stands
      paths.push_back(k.path);
      still.push_back(std::move(k));
      continue;
    }
    std::string path, reason;
    bool renew = false;
    if (!open_grant(k.grant, &path, &renew, &reason)) {
      put_why(why, k.path + " dropped: " + reason + "; pick it again");
      changed = true;
      continue;
    }
    if (path.empty()) path = k.path;
    if (renew || path != k.path) {
      std::string fresh, ignored;
      if (make_grant(path, &fresh, &ignored)) k.grant = std::move(fresh);
      k.path = path;
      changed = true;
    }
    paths.push_back(path);
    still.push_back(std::move(k));
  }
  if (changed) save(store, still, why);
  return paths;
}

bool forget_folder_access(std::string_view path, std::string_view store, std::string* why) {
  std::vector<KeptFolder> kept = load(store);
  const auto it =
      std::find_if(kept.begin(), kept.end(), [&](const KeptFolder& k) { return k.path == path; });
  if (it == kept.end()) return true;
  if (needed_here(it->path)) let_go(it->grant);
  kept.erase(it);
  return save(store, kept, why);
}

}  // namespace ge::platform
