// The system's password stores (key_store.hpp).
//
// ge:summary The key stores: SecItem, Credential Manager, libsecret, and the session's own
// ge:keywords key-store keychain secitem credwrite libsecret dlopen memory
// ge:skill replay platform
// ge:test tests/broadcast_key_test.cpp
#include "broadcast/key_store.hpp"

#include <map>
#include <utility>

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#elif defined(_WIN32)
#include <windows.h>

#include <wincred.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <dlfcn.h>
#endif

namespace ge::broadcast {

namespace {

class MemoryStore final : public KeyStore {
 public:
  std::string_view name() const override { return "this session"; }
  bool lasting() const override { return false; }
  bool save(std::string_view service, const StreamKey& key, std::string& /*error*/) override {
    keys_.insert_or_assign(std::string(service), key);
    return true;
  }
  bool load(std::string_view service, StreamKey& out, std::string& error) override {
    error.clear();
    const auto it = keys_.find(std::string(service));
    if (it == keys_.end()) return false;
    out = it->second;
    return true;
  }
  bool erase(std::string_view service, std::string& /*error*/) override {
    keys_.erase(std::string(service));
    return true;
  }

 private:
  std::map<std::string, StreamKey> keys_;
};

#if defined(__APPLE__)

class Keychain final : public KeyStore {
 public:
  explicit Keychain(std::string_view game) : game_(game) {}
  std::string_view name() const override { return "the keychain"; }
  bool lasting() const override { return true; }

  bool save(std::string_view service, const StreamKey& key, std::string& error) override {
    const std::string_view s = key.secret();
    const Ref<CFDataRef> data(CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(s.data()),
                                           static_cast<CFIndex>(s.size())));
    const Ref<CFMutableDictionaryRef> item = query(service);
    const Ref<CFMutableDictionaryRef> change(dictionary());
    CFDictionarySetValue(change.v, kSecValueData, data.v);
    OSStatus r = SecItemUpdate(item.v, change.v);
    if (r == errSecItemNotFound) {
      CFDictionarySetValue(item.v, kSecValueData, data.v);
      r = SecItemAdd(item.v, nullptr);
    }
    return said(r, error);
  }

  bool load(std::string_view service, StreamKey& out, std::string& error) override {
    error.clear();
    const Ref<CFMutableDictionaryRef> item = query(service);
    CFDictionarySetValue(item.v, kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(item.v, kSecMatchLimit, kSecMatchLimitOne);
    CFTypeRef found = nullptr;
    const OSStatus r = SecItemCopyMatching(item.v, &found);
    if (r == errSecItemNotFound) return false;
    if (!said(r, error)) return false;
    const Ref<CFDataRef> data(static_cast<CFDataRef>(found));
    out = StreamKey(std::string_view(reinterpret_cast<const char*>(CFDataGetBytePtr(data.v)),
                                     static_cast<size_t>(CFDataGetLength(data.v))));
    return !out.empty();
  }

  bool erase(std::string_view service, std::string& error) override {
    const Ref<CFMutableDictionaryRef> item = query(service);
    const OSStatus r = SecItemDelete(item.v);
    return r == errSecItemNotFound || said(r, error);
  }

 private:
  template <typename T>
  struct Ref {
    T v;
    explicit Ref(T p) : v(p) {}
    Ref(Ref&& o) noexcept : v(std::exchange(o.v, nullptr)) {}
    Ref(const Ref&) = delete;
    Ref& operator=(const Ref&) = delete;
    ~Ref() {
      if (v) CFRelease(v);
    }
  };

  static CFMutableDictionaryRef dictionary() {
    return CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks,
                                     &kCFTypeDictionaryValueCallBacks);
  }

  Ref<CFMutableDictionaryRef> query(std::string_view service) const {
    const auto text = [](std::string_view s) {
      return Ref<CFStringRef>(
          CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(s.data()),
                                  static_cast<CFIndex>(s.size()), kCFStringEncodingUTF8, false));
    };
    Ref<CFMutableDictionaryRef> d(dictionary());
    const Ref<CFStringRef> game = text(game_), account = text(service);
    CFDictionarySetValue(d.v, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(d.v, kSecAttrService, game.v);
    CFDictionarySetValue(d.v, kSecAttrAccount, account.v);
    return d;
  }

  static bool said(OSStatus r, std::string& error) {
    if (r == errSecSuccess) return true;
    error = "the keychain refused (error " + std::to_string(r) + ")";
    return false;
  }

  std::string game_;
};

#elif defined(_WIN32)

class CredentialManager final : public KeyStore {
 public:
  explicit CredentialManager(std::string_view game) : game_(game) {}
  std::string_view name() const override { return "Windows' Credential Manager"; }
  bool lasting() const override { return true; }

  bool save(std::string_view service, const StreamKey& key, std::string& error) override {
    std::wstring target = target_of(service), user = L"stream";
    const std::string_view s = key.secret();
    std::string blob(s);
    CREDENTIALW c{};
    c.Type = CRED_TYPE_GENERIC;
    c.TargetName = target.data();
    c.UserName = user.data();
    c.CredentialBlobSize = static_cast<DWORD>(blob.size());
    c.CredentialBlob = reinterpret_cast<LPBYTE>(blob.data());
    c.Persist = CRED_PERSIST_LOCAL_MACHINE;
    const bool ok = CredWriteW(&c, 0) != FALSE;
    const DWORD e = GetLastError();
    SecureZeroMemory(blob.data(), blob.size());
    return ok || said(e, error);
  }

  bool load(std::string_view service, StreamKey& out, std::string& error) override {
    error.clear();
    PCREDENTIALW c = nullptr;
    if (!CredReadW(target_of(service).c_str(), CRED_TYPE_GENERIC, 0, &c)) {
      const DWORD e = GetLastError();
      return e == ERROR_NOT_FOUND ? false : said(e, error);
    }
    out = StreamKey(
        std::string_view(reinterpret_cast<const char*>(c->CredentialBlob), c->CredentialBlobSize));
    SecureZeroMemory(c->CredentialBlob, c->CredentialBlobSize);
    CredFree(c);
    return !out.empty();
  }

  bool erase(std::string_view service, std::string& error) override {
    if (CredDeleteW(target_of(service).c_str(), CRED_TYPE_GENERIC, 0)) return true;
    const DWORD e = GetLastError();
    return e == ERROR_NOT_FOUND || said(e, error);
  }

 private:
  std::wstring target_of(std::string_view service) const {
    std::string s = game_;
    s.append("/stream/").append(service);
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
  }
  static bool said(DWORD e, std::string& error) {
    error = "Windows' Credential Manager refused (error " + std::to_string(e) + ")";
    return false;
  }

  std::string game_;
};

#elif defined(__linux__) && !defined(__ANDROID__)

// libsecret's simple calls, by its documented C interface; the library is opened, never linked, so
// a machine without a desktop starts the same game.
class SecretService final : public KeyStore {
 public:
  explicit SecretService(std::string_view game) : game_(game) {
    lib_ = dlopen("libsecret-1.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!lib_) return;
    store_ = reinterpret_cast<StoreCall*>(dlsym(lib_, "secret_password_store_sync"));
    lookup_ = reinterpret_cast<LookupCall*>(dlsym(lib_, "secret_password_lookup_sync"));
    clear_ = reinterpret_cast<ClearCall*>(dlsym(lib_, "secret_password_clear_sync"));
    free_ = reinterpret_cast<FreeCall*>(dlsym(lib_, "secret_password_free"));
  }
  // The library stays open: it starts threads of its own that outlive a call.
  ~SecretService() override = default;

  bool usable() const { return store_ && lookup_ && clear_ && free_; }
  std::string_view name() const override { return "the desktop's keyring"; }
  bool lasting() const override { return true; }

  bool save(std::string_view service, const StreamKey& key, std::string& error) override {
    const std::string s(service), secret(key.secret()), label = game_ + " stream key";
    Error* e = nullptr;
    const int ok = store_(&schema_, nullptr, label.c_str(), secret.c_str(), nullptr, &e, "game",
                          game_.c_str(), "service", s.c_str(), nullptr);
    return ok != 0 || said(error);
  }

  bool load(std::string_view service, StreamKey& out, std::string& error) override {
    error.clear();
    const std::string s(service);
    Error* e = nullptr;
    char* found =
        lookup_(&schema_, nullptr, &e, "game", game_.c_str(), "service", s.c_str(), nullptr);
    if (!found) return e ? said(error) : false;
    out = StreamKey(found);
    free_(found);
    return !out.empty();
  }

  bool erase(std::string_view service, std::string& error) override {
    const std::string s(service);
    Error* e = nullptr;
    clear_(&schema_, nullptr, &e, "game", game_.c_str(), "service", s.c_str(), nullptr);
    return !e || said(error);
  }

 private:
  struct Error;
  struct Attribute {
    const char* name;
    int type;  // 0: text
  };
  struct Schema {
    const char* name;
    int flags;
    Attribute attributes[32];
    int reserved = 0;
    void* reserved_pointers[7] = {};
  };
  using StoreCall = int(const Schema*, const char*, const char*, const char*, void*, Error**, ...);
  using LookupCall = char*(const Schema*, void*, Error**, ...);
  using ClearCall = int(const Schema*, void*, Error**, ...);
  using FreeCall = void(char*);

  static bool said(std::string& error) {
    error = "the desktop's keyring did not answer; it may be locked";
    return false;
  }

  std::string game_;
  Schema schema_{"org.gameengine.StreamKey", 0, {{"game", 0}, {"service", 0}}};
  void* lib_ = nullptr;
  StoreCall* store_ = nullptr;
  LookupCall* lookup_ = nullptr;
  ClearCall* clear_ = nullptr;
  FreeCall* free_ = nullptr;
};

#endif

}  // namespace

std::unique_ptr<KeyStore> memory_key_store() { return std::make_unique<MemoryStore>(); }

std::unique_ptr<KeyStore> system_key_store([[maybe_unused]] std::string_view game) {
#if defined(__APPLE__)
  return std::make_unique<Keychain>(game);
#elif defined(_WIN32)
  return std::make_unique<CredentialManager>(game);
#elif defined(__linux__) && !defined(__ANDROID__)
  auto s = std::make_unique<SecretService>(game);
  if (s->usable()) return s;
#endif
  return memory_key_store();
}

}  // namespace ge::broadcast
