// The sanitizer build's options, compiled into every executable of it (CMakeLists.txt,
// GE_SANITIZE). A null or a misaligned pointer is a trap there, and the address sanitizer leaves
// SIGILL to the system by default: a program would die with no word. It answers with the stack
// instead. ASAN_OPTIONS in the environment is read after these and wins.
//
// ge:summary The address sanitizer's defaults: a trapped check is reported with its stack
// ge:keywords asan ubsan sanitizer trap sigill handle-sigill null-pointer misaligned ill
// ge:keywords default-options
// ge:skill build

extern "C" const char* __asan_default_options();
extern "C" const char* __asan_default_options() { return "handle_sigill=1"; }
