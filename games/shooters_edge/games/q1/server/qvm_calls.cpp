// The compiled module's system calls (qvm_server.hpp's `qvm_syscall`): the module's view of the
// server, by number. Arguments arrive as raw words (`a[1]` the first): ints, float bits, VM
// addresses; a vector is three float arguments, a pointer to one three floats in memory. Every
// address the server reads or writes is checked against the module's memory (a VM fault naming
// the call otherwise), a null string reads as "", an entity number must be below the entity limit
// and an entity address must land exactly on a record of an entity in use.
//
// THE WORLD: a call that reads where entities are (the traces, dropping to the floor, the step
// move) first writes the module's records to the loop (`qvm_flush`); one that moves something
// writes the loop back into the records after (`qvm_refresh`). A call that may run module code
// again (a touch from a move, the console's `mod`, a user info change) keeps the module's `self`,
// `other` and `time` across it.
//
// What each call does is the server's builtin of the same purpose with the differences the module
// form has: entity numbers in and out (find, findradius and nextclient take and give record
// addresses), results written into buffers the module passes, findradius one step a call, ints
// for the message writes, flags on the prints and stuffcmd, changelevel checking the map exists.
// The extension calls bound through map_extension are the three per-entity value calls (alpha and
// colormod); every other unbound number past 93 stops the module ("bad system call").
//
// ge:summary The compiled module's system calls: entities, traces, prints, messages, cvars, files
// ge:keywords qvm syscall system-call entity_token spawn remove setmodel traceline tracecapsule
// ge:keywords findradius find nextclient infokey cvar argv tokenize readcmd executecmd strlcpy
// ge:keywords strlcat strftime fs_open fs_filelist map_extension extfieldptr alpha colormod
// ge:skill quakec shooter
// ge:test tests/shooters_edge_qvm_server_test.cpp
#include "shooters_edge/games/q1/server/qvm_server.hpp"

#include "shooters_edge/games/q1/server/qvm_calls_internal.hpp"

namespace shooters_edge::server {

using namespace detail::qvm_calls;

namespace detail::qvm_calls {

// EVERY CALL HAS ITS ANSWER: a function of the server and the call's words (a[0] the call's
// number, its arguments from a[1]), listed by number in kCalls below.
using Call = int32_t (*)(QvmServer& s, const int32_t* a);

// The eight message writes: the call's number says which.
int32_t write_call(QvmServer& s, const int32_t* a) {
  write(s, a[0], a);
  return 0;
}

// The seven maths calls, the first of them kFirstMaths: the answer is a float's bits.
constexpr int kFirstMaths = 49;
int32_t maths_call(QvmServer&, const int32_t* a) {
  using Maths = double (*)(double x, const int32_t* words);
  static constexpr Maths kMaths[] = {
      [](double x, const int32_t*) { return libm::sin(x); },
      [](double x, const int32_t*) { return libm::cos(x); },
      [](double x, const int32_t* words) {
        return libm::atan2(x, static_cast<double>(fa(words, 2)));
      },
      [](double x, const int32_t*) { return std::sqrt(x); },
      [](double x, const int32_t*) { return std::floor(x); },
      [](double x, const int32_t*) { return std::ceil(x); },
      [](double x, const int32_t*) { return libm::acos(x); },
  };
  return fr(static_cast<float>(kMaths[a[0] - kFirstMaths](fa(a, 1), a)));
}

int32_t call_api_version(QvmServer&, const int32_t*) { return kQvmApiVersion; }

int32_t call_dprint(QvmServer& s, const int32_t* a) {
  const std::string t = text(s, a[1], "dprint");
  if (s.cvars.find("developer")->on()) qvm_print(s, t);
  return 0;
}

int32_t call_error(QvmServer& s, const int32_t* a) {
  const std::string t = text(s, a[1], "error");
  s.map_stopped = true;
  s.stop_reason = "Program error: " + t;
  qvm_print(s, s.stop_reason);
  return fail(s, s.stop_reason);
}

int32_t call_entity_token(QvmServer& s, const int32_t* a) { return entity_token(s, a[1], a[2]); }

int32_t call_spawn(QvmServer& s, const int32_t*) { return spawn(s); }

int32_t call_remove(QvmServer& s, const int32_t* a) {
  remove(s, a[1]);
  return 0;
}

int32_t call_precache_sound(QvmServer& s, const int32_t* a) {
  precache(s, a[1], s.sounds, kMaxSounds, "precache_sound");
  return 0;
}

int32_t call_precache_model(QvmServer& s, const int32_t* a) {
  precache(s, a[1], s.models, kMaxModels, "precache_model");
  return 0;
}

int32_t call_lightstyle(QvmServer& s, const int32_t* a) {
  lightstyle(s, a[1], a[2]);
  return 0;
}

int32_t call_setorigin(QvmServer& s, const int32_t* a) {
  if (const int e = number_arg(s, a[1], "setorigin"); e >= 0) setorigin(s, e, va(a, 2));
  return 0;
}

int32_t call_setsize(QvmServer& s, const int32_t* a) {
  if (const int e = number_arg(s, a[1], "setsize"); e >= 0) setsize(s, e, va(a, 2), va(a, 5));
  return 0;
}

int32_t call_setmodel(QvmServer& s, const int32_t* a) {
  if (const int e = number_arg(s, a[1], "setmodel"); e >= 0) setmodel(s, e, a[2]);
  return 0;
}

int32_t call_bprint(QvmServer& s, const int32_t* a) {
  bprint(s, a[1], a[2], a[3]);
  return 0;
}

int32_t call_sprint(QvmServer& s, const int32_t* a) {
  sprint(s, a[1], a[2], a[3]);
  return 0;
}

int32_t call_centerprint(QvmServer& s, const int32_t* a) {
  centerprint(s, a[1], a[2]);
  return 0;
}

int32_t call_ambientsound(QvmServer& s, const int32_t* a) {
  ambientsound(s, va(a, 1), a[4], fa(a, 5), fa(a, 6));
  return 0;
}

int32_t call_sound(QvmServer& s, const int32_t* a) {
  if (const int e = number_arg(s, a[1], "sound"); e >= 0)
    sound(s, e, a[2], a[3], fa(a, 4), fa(a, 5));
  return 0;
}

int32_t call_traceline(QvmServer& s, const int32_t* a) {
  trace(s, va(a, 1), {}, {}, va(a, 4), a[7], a[8], true);
  return 0;
}

int32_t call_checkclient(QvmServer& s, const int32_t*) { return checkclient(s); }

int32_t call_stuffcmd(QvmServer& s, const int32_t* a) {
  stuffcmd(s, a[1], a[2], a[3]);
  return 0;
}

int32_t call_localcmd(QvmServer& s, const int32_t* a) {
  s.command_buffer += text(s, a[1], "localcmd");
  return 0;
}

int32_t call_cvar(QvmServer& s, const int32_t* a) {
  const ge::console::Cvar* c = s.cvars.find(text(s, a[1], "cvar"));
  return fr(c == nullptr ? 0.0f : static_cast<float>(c->number));
}

int32_t call_cvar_set(QvmServer& s, const int32_t* a) {
  cvar_set(s, text(s, a[1], "cvar_set"), text(s, a[2], "cvar_set"));
  return 0;
}

int32_t call_findradius(QvmServer& s, const int32_t* a) {
  return findradius(s, a[1], a[2], fa(a, 3));
}

int32_t call_walkmove(QvmServer& s, const int32_t* a) {
  if (const int e = number_arg(s, a[1], "walkmove"); e >= 0)
    return walkmove(s, e, fa(a, 2), fa(a, 3));
  return 0;
}

int32_t call_droptofloor(QvmServer& s, const int32_t* a) {
  if (const int e = number_arg(s, a[1], "droptofloor"); e >= 0) return droptofloor(s, e);
  return 0;
}

int32_t call_checkbottom(QvmServer& s, const int32_t* a) {
  sim::QvmProgram& q = s.q;
  if (const int e = number_arg(s, a[1], "checkbottom"); e >= 0) {
    sim::qvm_flush(q);
    return check_bottom(s.sv, e) ? 1 : 0;
  }
  return 0;
}

int32_t call_pointcontents(QvmServer& s, const int32_t* a) {
  return has_entities(s, "pointcontents") ? sh::world_contents(s.sv, va(a, 1)) : 0;
}

int32_t call_nextent(QvmServer& s, const int32_t* a) { return nextent(s, a[1]); }

int32_t call_aim(QvmServer&, const int32_t*) { return 0; }

int32_t call_makestatic(QvmServer& s, const int32_t* a) {
  if (const int e = number_arg(s, a[1], "makestatic"); e >= 0) makestatic(s, e);
  return 0;
}

int32_t call_setspawnparms(QvmServer& s, const int32_t* a) {
  if (const int e = number_arg(s, a[1], "setspawnparms"); e >= 0) setspawnparms(s, e);
  return 0;
}

int32_t call_changelevel(QvmServer& s, const int32_t* a) {
  const std::string map = text(s, a[1], "changelevel");
  const std::string ent = text(s, a[2], "changelevel");
  if (!vm_of(s).fault.empty() || s.changelevel_queued) return 0;
  std::vector<uint8_t> probe;
  if (s.opt.read_file != nullptr &&
      !s.opt.read_file(s.opt.files_ctx, "maps/" + map + ".bsp", probe)) {
    qvm_print(s, "Can't find maps/" + map + ".bsp");
    return 0;
  }
  s.changelevel_queued = true;
  s.command_buffer += "map " + map + (ent.empty() ? "" : " " + ent) + "\n";
  return 0;
}

int32_t call_logfrag(QvmServer& s, const int32_t* a) {
  logfrag(s, a[1], a[2]);
  return 0;
}

int32_t call_infokey(QvmServer& s, const int32_t* a) {
  const std::string key = text(s, a[2], "infokey");
  if (!vm_of(s).fault.empty()) return 0;
  put(s, a[3], a[4], infokey(s, a[1], key), "infokey");
  return 0;
}

int32_t call_multicast(QvmServer& s, const int32_t* a) {
  multicast(s, va(a, 1), a[4]);
  return 0;
}

int32_t call_disableupdates(QvmServer&, const int32_t*) {
  return 0;  // disableupdates: every client gets every update here
}

int32_t call_flushsignon(QvmServer&, const int32_t*) {
  return 0;  // flushsignon: the signon is one stream here
}

int32_t call_memset(QvmServer& s, const int32_t* a) {
  if (a[3] < 0) return fail(s, "memset: a negative count");
  uint8_t* p = pg::qvm_ptr(vm_of(s), a[1], static_cast<uint32_t>(a[3]), "memset");
  if (p != nullptr) std::memset(p, a[2] & 0xff, static_cast<size_t>(a[3]));
  return a[1];
}

int32_t call_memcpy(QvmServer& s, const int32_t* a) {
  if (a[3] < 0) return fail(s, "memcpy: a negative count");
  uint8_t* d = pg::qvm_ptr(vm_of(s), a[1], static_cast<uint32_t>(a[3]), "memcpy");
  const uint8_t* src = pg::qvm_ptr(vm_of(s), a[2], static_cast<uint32_t>(a[3]), "memcpy");
  if (d != nullptr && src != nullptr) std::memmove(d, src, static_cast<size_t>(a[3]));
  return a[1];
}

int32_t call_strncpy(QvmServer& s, const int32_t* a) {
  if (a[3] < 0) return fail(s, "strncpy: a negative count");
  uint8_t* d = pg::qvm_ptr(vm_of(s), a[1], static_cast<uint32_t>(a[3]), "strncpy");
  const int64_t n = bounded_len(s, a[2], a[3], "strncpy");
  if (d == nullptr || n < 0) return a[1];
  std::memmove(d, vm_of(s).mem.data() + static_cast<uint32_t>(a[2]), static_cast<size_t>(n));
  std::memset(d + n, 0, static_cast<size_t>(a[3] - n));
  return a[1];
}

int32_t call_argc(QvmServer& s, const int32_t*) { return s.words.count; }

int32_t call_argv(QvmServer& s, const int32_t* a) {
  const char* w = a[1] >= 0 && a[1] < s.words.count ? pg::word(s.words, a[1]) : "";
  put(s, a[2], a[3], w, "argv");
  return 0;
}

int32_t call_tracecapsule(QvmServer& s, const int32_t* a) {
  trace(s, va(a, 1), va(a, 9), va(a, 12), va(a, 4), a[7], a[8], false);
  return 0;
}

int32_t call_fs_open(QvmServer& s, const int32_t* a) { return fs_open(s, a[1], a[2], a[3]); }

int32_t call_fs_close(QvmServer& s, const int32_t* a) {
  if (QvmFile* f = file_of(s, a[1])) close_file(*f);
  return 0;
}

int32_t call_fs_read(QvmServer& s, const int32_t* a) { return fs_read(s, a[1], a[2], a[3]); }

int32_t call_fs_write(QvmServer& s, const int32_t* a) { return fs_write(s, a[1], a[2], a[3]); }

int32_t call_fs_seek(QvmServer& s, const int32_t* a) { return fs_seek(s, a[1], a[2], a[3]); }

int32_t call_fs_tell(QvmServer& s, const int32_t* a) {
  const QvmFile* f = file_of(s, a[1]);
  return f == nullptr ? 0 : static_cast<int32_t>(f->write ? f->bytes.size() : f->pos);
}

int32_t call_fs_filelist(QvmServer& s, const int32_t* a) {
  return fs_filelist(s, a[1], a[2], a[3], a[4], a[5]);
}

int32_t call_cvar_set_float(QvmServer& s, const int32_t* a) {
  cvar_set(s, text(s, a[1], "cvar_set_float"), float_text(fa(a, 2)));
  return 0;
}

int32_t call_cvar_string(QvmServer& s, const int32_t* a) {
  const ge::console::Cvar* c = s.cvars.find(text(s, a[1], "cvar_string"));
  put(s, a[2], a[3], c == nullptr ? "" : c->value, "cvar_string");
  return 0;
}

int32_t call_map_extension(QvmServer& s, const int32_t* a) { return map_extension(s, a[1], a[2]); }

int32_t call_strcmp(QvmServer& s, const int32_t* a) {
  return compare(s, a[1], a[2], INT64_MAX / 2, false, "strcmp");
}

int32_t call_strncmp(QvmServer& s, const int32_t* a) {
  return a[3] <= 0 ? 0 : compare(s, a[1], a[2], a[3], false, "strncmp");
}

int32_t call_stricmp(QvmServer& s, const int32_t* a) {
  return compare(s, a[1], a[2], INT64_MAX / 2, true, "stricmp");
}

int32_t call_strnicmp(QvmServer& s, const int32_t* a) {
  return a[3] <= 0 ? 0 : compare(s, a[1], a[2], a[3], true, "strnicmp");
}

int32_t call_find(QvmServer& s, const int32_t* a) { return find(s, a[1], a[2], a[3]); }

int32_t call_executecmd(QvmServer& s, const int32_t*) {
  run_lines(s);
  return 0;
}

int32_t call_conprint(QvmServer& s, const int32_t* a) {
  qvm_print(s, text(s, a[1], "conprint"));
  return 0;
}

int32_t call_readcmd(QvmServer& s, const int32_t* a) { return readcmd(s, a[1], a[2], a[3]); }

int32_t call_redirectcmd(QvmServer& s, const int32_t* a) {
  redirectcmd(s, a[1], a[2]);
  return 0;
}

int32_t call_add_bot(QvmServer& s, const int32_t* a) { return add_bot(s, a[1], a[2], a[3], a[4]); }

int32_t call_remove_bot(QvmServer& s, const int32_t* a) {
  remove_bot(s, a[1]);
  return 0;
}

int32_t call_set_bot_userinfo(QvmServer& s, const int32_t* a) {
  set_bot_userinfo(s, a[1], a[2], a[3]);
  return 0;
}

int32_t call_set_bot_cmd(QvmServer& s, const int32_t* a) {
  set_bot_cmd(s, a);
  return 0;
}

int32_t call_strftime(QvmServer& s, const int32_t* a) {
  return strftime_(s, a[1], a[2], a[3], a[4]);
}

int32_t call_args(QvmServer& s, const int32_t* a) {
  put(s, a[1], a[2], s.words.args, "args");
  return 0;
}

int32_t call_tokenize(QvmServer& s, const int32_t* a) {
  const std::string t = text(s, a[1], "tokenize");
  pg::tokenize_words(t.c_str(), s.words);
  return s.words.count;
}

int32_t call_strlcpy(QvmServer& s, const int32_t* a) { return strlcpy_(s, a[1], a[2], a[3]); }

int32_t call_strlcat(QvmServer& s, const int32_t* a) { return strlcat_(s, a[1], a[2], a[3]); }

int32_t call_makevectors(QvmServer& s, const int32_t* a) {
  makevectors(s, a[1]);
  return 0;
}

int32_t call_nextclient(QvmServer& s, const int32_t* a) { return nextclient(s, a[1]); }

int32_t call_precache_vwep_model(QvmServer& s, const int32_t* a) { return precache_vwep(s, a[1]); }

int32_t call_setpause(QvmServer& s, const int32_t* a) {
  const bool want = a[1] != 0;
  if (want != s.paused) qvm_pause(s, -1, want);
  return 0;
}

int32_t call_setuserinfo(QvmServer& s, const int32_t* a) {
  setuserinfo(s, a[1], a[2], a[3], a[4]);
  return 0;
}

int32_t call_movetogoal(QvmServer& s, const int32_t* a) { return movetogoal(s, fa(a, 1)); }

int32_t call_visibleto(QvmServer& s, const int32_t* a) {
  const int viewer = number_arg(s, a[1], "visibleto");
  return viewer < 0 ? 0 : visibleto(s, viewer, a[2], a[3], a[4]);
}

// THE SERVER'S ANSWERS, by the call's number: the call's name and its answer.
struct Answer {
  const char* name;
  Call run;
};
constexpr Answer kCalls[] = {
    {"api_version", call_api_version},
    {"dprint", call_dprint},
    {"error", call_error},
    {"entity_token", call_entity_token},
    {"spawn", call_spawn},
    {"remove", call_remove},
    {"precache_sound", call_precache_sound},
    {"precache_model", call_precache_model},
    {"lightstyle", call_lightstyle},
    {"setorigin", call_setorigin},
    {"setsize", call_setsize},
    {"setmodel", call_setmodel},
    {"bprint", call_bprint},
    {"sprint", call_sprint},
    {"centerprint", call_centerprint},
    {"ambientsound", call_ambientsound},
    {"sound", call_sound},
    {"traceline", call_traceline},
    {"checkclient", call_checkclient},
    {"stuffcmd", call_stuffcmd},
    {"localcmd", call_localcmd},
    {"cvar", call_cvar},
    {"cvar_set", call_cvar_set},
    {"findradius", call_findradius},
    {"walkmove", call_walkmove},
    {"droptofloor", call_droptofloor},
    {"checkbottom", call_checkbottom},
    {"pointcontents", call_pointcontents},
    {"nextent", call_nextent},
    {"aim", call_aim},
    {"makestatic", call_makestatic},
    {"setspawnparms", call_setspawnparms},
    {"changelevel", call_changelevel},
    {"logfrag", call_logfrag},
    {"infokey", call_infokey},
    {"multicast", call_multicast},
    {"disableupdates", call_disableupdates},
    {"writebyte", write_call},
    {"writechar", write_call},
    {"writeshort", write_call},
    {"writelong", write_call},
    {"writeangle", write_call},
    {"writecoord", write_call},
    {"writestring", write_call},
    {"writeentity", write_call},
    {"flushsignon", call_flushsignon},
    {"memset", call_memset},
    {"memcpy", call_memcpy},
    {"strncpy", call_strncpy},
    {"sin", maths_call},
    {"cos", maths_call},
    {"atan2", maths_call},
    {"sqrt", maths_call},
    {"floor", maths_call},
    {"ceil", maths_call},
    {"acos", maths_call},
    {"argc", call_argc},
    {"argv", call_argv},
    {"tracecapsule", call_tracecapsule},
    {"fs_open", call_fs_open},
    {"fs_close", call_fs_close},
    {"fs_read", call_fs_read},
    {"fs_write", call_fs_write},
    {"fs_seek", call_fs_seek},
    {"fs_tell", call_fs_tell},
    {"fs_filelist", call_fs_filelist},
    {"cvar_set_float", call_cvar_set_float},
    {"cvar_string", call_cvar_string},
    {"map_extension", call_map_extension},
    {"strcmp", call_strcmp},
    {"strncmp", call_strncmp},
    {"stricmp", call_stricmp},
    {"strnicmp", call_strnicmp},
    {"find", call_find},
    {"executecmd", call_executecmd},
    {"conprint", call_conprint},
    {"readcmd", call_readcmd},
    {"redirectcmd", call_redirectcmd},
    {"add_bot", call_add_bot},
    {"remove_bot", call_remove_bot},
    {"set_bot_userinfo", call_set_bot_userinfo},
    {"set_bot_cmd", call_set_bot_cmd},
    {"strftime", call_strftime},
    {"args", call_args},
    {"tokenize", call_tokenize},
    {"strlcpy", call_strlcpy},
    {"strlcat", call_strlcat},
    {"makevectors", call_makevectors},
    {"nextclient", call_nextclient},
    {"precache_vwep_model", call_precache_vwep_model},
    {"setpause", call_setpause},
    {"setuserinfo", call_setuserinfo},
    {"movetogoal", call_movetogoal},
    {"visibleto", call_visibleto},
};

int32_t dispatch(QvmServer& s, int number, const int32_t* a) {
  if (number >= 0 && number < static_cast<int>(std::size(kCalls))) return kCalls[number].run(s, a);
  if (number >= 256 && number < 512) {
    switch (s.bound[number - 256]) {
      case kBindMapExt:
        return ext_token(s, a[1]);
      case kBindSetExt:
        return ext_copy(s, true, a[1], a[2], a[3], a[4]);
      case kBindGetExt:
        return ext_copy(s, false, a[1], a[2], a[3], a[4]);
      default:
        break;
    }
  }
  return fail(s, "bad system call " + std::to_string(number) +
                     " (not one this server answers, nor bound by map_extension)");
}

}  // namespace detail::qvm_calls

int32_t qvm_syscall(void* user, pg::Qvm& /*vm*/, const int32_t* args) {
  QvmServer& s = srv(user);
  const int number = args[0];
  if (number >= 0 && number < kQvmSyscalls) s.syscall_counts[number]++;
  return dispatch(s, number, args);
}

const char* qvm_syscall_name(int number) {
  if (number >= 0 && number < static_cast<int>(std::size(kCalls))) return kCalls[number].name;
  if (number >= 256 && number < 512) return "extension";
  return "";
}

void qvm_close_files(QvmServer& s) {
  for (QvmFile& f : s.files) close_file(f);
}

}  // namespace shooters_edge::server
