// WHERE A STREAM KEY IS KEPT BETWEEN SESSIONS (docs/replays.md § Broadcasting to a video service):
// the operating system's own keeper of passwords, never a file of ours.
//
//   macOS, iOS   the keychain
//   Windows      Credential Manager
//   Linux        the desktop's secret service (GNOME Keyring, KWallet) through libsecret, opened
//                when it is asked for; a machine without one keeps no key, and says so
//
// A key is kept under the game's name and the service's word. `memory_key_store` keeps them for the
// session alone: the tests', and what a machine with no keeper falls back to.
//
// ge:summary The stream key in the system's password store: keychain, Credential Manager, libsecret
// ge:keywords key-store keychain credential-manager libsecret secret-service stream-key password
// ge:skill replay platform
// ge:test tests/broadcast_key_test.cpp
#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "broadcast/stream_key.hpp"

namespace ge::broadcast {

class KeyStore {
 public:
  virtual ~KeyStore() = default;

  // Where the keys go, for the player: "the keychain".
  virtual std::string_view name() const = 0;
  // Whether a key outlives the session.
  virtual bool lasting() const = 0;
  virtual bool save(std::string_view service, const StreamKey& key, std::string& error) = 0;
  // False with an empty `error` when none is kept.
  virtual bool load(std::string_view service, StreamKey& out, std::string& error) = 0;
  virtual bool erase(std::string_view service, std::string& error) = 0;
};

// The system's store under `game`'s name; the session's own where the system has none.
std::unique_ptr<KeyStore> system_key_store(std::string_view game);
std::unique_ptr<KeyStore> memory_key_store();

}  // namespace ge::broadcast
