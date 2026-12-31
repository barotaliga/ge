// Quake's recording formats read (client/demos/demo.hpp holds the stream state every game's reader
// shares): the single-player demo (`.dem`), the client recording (`.qwd`, and its voice form
// `.qwdv`) and the multiview recording (`.mvd`, `.mvdv`). Quake's row of the client module table
// (q1_module.cpp) tries them after every game's own format (`demo_begin_last`), and its
// conversions between them (`convert_stream`, q1_convert_*.cpp).
//
// ge:summary Quake's recording formats: the readers, their open and next frame, the conversions
// ge:keywords q1-demo dem qwd mvd single client multiview read_single_messages
// ge:keywords read_client_messages next_multiview q1_demo_begin q1_demo_next q1_convert_stream
// ge:skill shooter
// ge:test tests/shooters_edge_demo_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_convert.hpp"

namespace shooters_edge::client {

// One message stream (a single-player block, a client packet's payload) into `d.state`. False
// with the reason in `error`.
bool read_single_messages(Demo& d, DemoMsg& m, std::string& error);
bool read_client_messages(Demo& d, DemoMsg& m, std::string& error);
// The multiview format's next frame (is_multiview, demo.hpp, tells the format).
DemoRead next_multiview(Demo& d, std::string& error);

// `out` begun as one of Quake's recordings when `bytes` is one (a voice recording's header
// taken off `bytes`): 1 begun, 0 none of them, -1 refused with the reason in `error`.
int q1_demo_begin(std::vector<uint8_t>& bytes, Demo& out, std::string& error);
// The next frame of a recording q1_demo_begin began.
DemoRead q1_demo_next(Demo& d, std::string& error);

// The conversions between Quake's formats, one stream each (q1_convert_*.cpp), and the stream
// for a pair (`from`, `to`) of them (null: not Quake's pair).
std::unique_ptr<ConvertStream> single_to_multiview_stream();
std::unique_ptr<ConvertStream> single_to_client_stream();
// A single-player demo's levels of the larger limits (666, 999) rewritten as protocol 15, a level
// already in 15 as it is (q1_convert_single_wide.cpp); the single converters read through it.
std::unique_ptr<ConvertStream> single_to_15_stream();
std::unique_ptr<ConvertStream> multiview_to_client_stream();
std::unique_ptr<ConvertStream> client_to_multiview_stream();
std::unique_ptr<ConvertStream> multiview_to_single_stream();
// A client recording to a single-player demo: made a multiview recording first, then read back
// riding the recorder (q1_demo.cpp).
std::unique_ptr<ConvertStream> client_to_single_stream();
std::unique_ptr<ConvertStream> q1_convert_stream(DemoFormat from, DemoFormat to);

}  // namespace shooters_edge::client
