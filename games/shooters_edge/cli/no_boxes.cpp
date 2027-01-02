// Windows' boxes about a file that is no program, turned off (no_boxes.hpp).
//
// ge:summary no_program_boxes: SetErrorMode on Windows, nothing elsewhere
// ge:keywords secli windows hang message-box critical-error
// ge:skill agent-interface
#include "shooters_edge/cli/no_boxes.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace shooters_edge::cli {

void no_program_boxes() {
#ifdef _WIN32
  SetErrorMode(GetErrorMode() | SEM_FAILCRITICALERRORS);
#endif
}

}  // namespace shooters_edge::cli
