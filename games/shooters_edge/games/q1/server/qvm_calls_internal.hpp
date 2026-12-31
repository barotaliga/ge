// The compiled module's system calls, the parts their files share (qvm_server.hpp): the layout's
// fields, the extension tokens, the words read as floats and vectors. Not part of the public API.
//
// ge:summary The compiled module's system calls: the helpers qvm_calls*.cpp share
// ge:keywords qvm syscall-helpers
// ge:skill quakec shooter
// ge:test tests/shooters_edge_qvm_server_test.cpp
#pragma once

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>

#include "core/libm/libm.hpp"
#include "quakec/layout.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/games/q1/server/builtins.hpp"
#include "shooters_edge/games/q1/server/qvm_server.hpp"
#include "shooters_edge/server/shot_help.hpp"

namespace shooters_edge::server {
namespace detail::qvm_calls {
namespace pg = ge::quakec;
namespace libm = ge::core::libm;

inline const pg::LayoutFields& F = pg::kMultiplayerLayout.f;
inline const pg::LayoutGlobals& G = pg::kMultiplayerLayout.g;

constexpr int kExtAlpha = 1, kExtColormod = 2;  // MapExtFieldPtr's tokens: 0x4500 | id
constexpr int kBindMapExt = 1, kBindSetExt = 2, kBindGetExt = 3;
constexpr size_t kCaptureBytes = 1340;  // a redirected print's piece
constexpr int kPrintHigh = 2;

inline QvmServer& srv(void* user) { return *static_cast<QvmServer*>(user); }
inline pg::Qvm& vm_of(QvmServer& s) { return s.q.vm; }
inline float fa(const int32_t* a, int i) { return pg::qvm_float(a[i]); }
inline sh::Vec3f va(const int32_t* a, int i) { return {fa(a, i), fa(a, i + 1), fa(a, i + 2)}; }
inline int32_t fr(float f) { return pg::qvm_bits(f); }

// The module's self, other and time, kept across a call that may run module code.
struct Kept {
  int32_t self, other, time;
};

int32_t fail(QvmServer& s, const std::string& why);
std::string text(QvmServer& s, int32_t addr, const char* what);
bool put(QvmServer& s, int32_t buf, int32_t size, std::string_view t, const char* what);
bool has_entities(QvmServer& s, const char* what);
int number_arg(QvmServer& s, int32_t n, const char* what, bool used = true);
int address(QvmServer& s, int32_t addr, const char* what);
void push(QvmServer& s, NetEvent ev);
int client_slot(const QvmServer& s, int e);
uint32_t everyone(const QvmServer& s);
uint32_t reaching(const QvmServer& s, sh::Vec3f where, bool see);
int list_index(const std::vector<std::string>& list, std::string_view name);
Kept keep(const QvmServer& s);
void restore(QvmServer& s, const Kept& k);
int32_t entity_token(QvmServer& s, int32_t buf, int32_t size);
int32_t spawn(QvmServer& s);
void remove(QvmServer& s, int32_t n);
void setorigin(QvmServer& s, int e, sh::Vec3f o);
void setsize(QvmServer& s, int e, sh::Vec3f mins, sh::Vec3f maxs);
void setmodel(QvmServer& s, int e, int32_t name_at);
int32_t nextent(QvmServer& s, int32_t n);
int32_t nextclient(QvmServer& s, int32_t addr);
int32_t find(QvmServer& s, int32_t start_at, int32_t fofs, int32_t want_at);
int32_t findradius(QvmServer& s, int32_t start_at, int32_t org_at, float rad);
int32_t checkclient(QvmServer& s);
void makestatic(QvmServer& s, int e);
void setspawnparms(QvmServer& s, int e);
void makevectors(QvmServer& s, int32_t at);
int32_t visibleto(QvmServer& s, int viewer, int first, int32_t len, int32_t buf);
void trace(QvmServer& s, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f end,
           int32_t nomonsters, int32_t pass_n, bool lag);
int32_t walkmove(QvmServer& s, int e, float yaw, float dist);
int32_t movetogoal(QvmServer& s, float dist);
int32_t droptofloor(QvmServer& s, int e);
void precache(QvmServer& s, int32_t at, std::vector<std::string>& list, int cap, const char* what);
int32_t precache_vwep(QvmServer& s, int32_t at);
void sound(QvmServer& s, int e, int32_t channel, int32_t sample_at, float volume,
           float attenuation);
void ambientsound(QvmServer& s, sh::Vec3f pos, int32_t sample_at, float vol, float att);
void lightstyle(QvmServer& s, int32_t style, int32_t at);
void bprint(QvmServer& s, int32_t level, int32_t at, int32_t flags);
void sprint(QvmServer& s, int32_t n, int32_t level, int32_t at);
void centerprint(QvmServer& s, int32_t n, int32_t at);
void stuffcmd(QvmServer& s, int32_t n, int32_t at, int32_t flags);
void logfrag(QvmServer& s, int32_t killer_n, int32_t killed_n);
void write(QvmServer& s, int number, const int32_t* a);
void multicast(QvmServer& s, sh::Vec3f at, int32_t to);
void cvar_set(QvmServer& s, const std::string& name, const std::string& value);
std::string float_text(float v);
void run_lines(QvmServer& s);
int32_t readcmd(QvmServer& s, int32_t line_at, int32_t buf, int32_t size);
void redirectcmd(QvmServer& s, int32_t client_at, int32_t line_at);
int32_t map_extension(QvmServer& s, int32_t name_at, int32_t num);
int32_t ext_token(QvmServer& s, int32_t name_at);
int32_t ext_copy(QvmServer& s, bool set, int32_t ent_at, int32_t token, int32_t mem, int32_t size);
std::string infokey(QvmServer& s, int32_t n, const std::string& key);
void setuserinfo(QvmServer& s, int32_t n, int32_t key_at, int32_t value_at, int32_t flags);
int32_t add_bot(QvmServer& s, int32_t name_at, int32_t bottom, int32_t top, int32_t skin_at);
void remove_bot(QvmServer& s, int32_t n);
void set_bot_userinfo(QvmServer& s, int32_t n, int32_t key_at, int32_t value_at);
void set_bot_cmd(QvmServer& s, const int32_t* a);
void close_file(QvmFile& f);
int32_t fs_open(QvmServer& s, int32_t name_at, int32_t handle_at, int32_t mode);
QvmFile* file_of(QvmServer& s, int32_t handle);
int32_t fs_read(QvmServer& s, int32_t buf, int32_t count, int32_t handle);
int32_t fs_write(QvmServer& s, int32_t buf, int32_t count, int32_t handle);
int32_t fs_seek(QvmServer& s, int32_t handle, int32_t offset, int32_t origin);
int32_t fs_filelist(QvmServer& s, int32_t path_at, int32_t pattern_at, int32_t buf, int32_t size,
                    int32_t flags);
int64_t bounded_len(QvmServer& s, int32_t addr, int64_t cap, const char* what);
int32_t strlcpy_(QvmServer& s, int32_t dst, int32_t src, int32_t size);
int32_t strlcat_(QvmServer& s, int32_t dst, int32_t src, int32_t size);
int32_t compare(QvmServer& s, int32_t a_at, int32_t b_at, int64_t n, bool fold, const char* what);
int32_t strftime_(QvmServer& s, int32_t buf, int32_t size, int32_t format_at, int32_t offset);

}  // namespace detail::qvm_calls

}  // namespace shooters_edge::server
