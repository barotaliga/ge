// The browser's side of a web viewer, defined (browser.hpp). Built only for Emscripten.
//
// ge:summary The web viewer's page calls defined: fetch, the paint, the canvas, the status line
// ge:keywords web browser emscripten em-async-js fetch request-animation-frame websocket
// ge:keywords webtransport datagram server-certificate-hashes wt_open wt_pipe
// ge:keywords show_pointer hide-cursor
// ge:keywords keys pointer scancode take_input take_play_input pointer-lock mouse-look keyup
// ge:skill net
#include "web/browser.hpp"

#include <emscripten/emscripten.h>
#include <emscripten/html5.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string_view>

#include "input/event.hpp"
#include "input/state.hpp"
#include "net/pieces.hpp"
#include "net/status.hpp"
#include "ui/play_bar.hpp"
#include "web/unlock.hpp"

namespace {

// The most bytes of the scores' record: twice as many letters must fit a request's head.
constexpr size_t kScoresRecord = 3000;

std::string hex_of(std::string_view bytes) {
  constexpr char kHex[] = "0123456789abcdef";
  std::string hex;
  for (const char c : bytes) {
    hex += kHex[static_cast<unsigned char>(c) >> 4];
    hex += kHex[static_cast<unsigned char>(c) & 15];
  }
  return hex;
}

// 0 with the bytes in a malloc'd block; the HTTP status when it was not 2xx; -1 when no answer.
// With a label, the status line and the page's bar (#viewer-bar) follow the download.
EM_ASYNC_JS(int, ge_web_fetch, (const char* url, uint8_t** out, int* len, const char* label), {
  try {
    const r = await fetch(UTF8ToString(url));
    if (!r.ok) return r.status;
    const said = UTF8ToString(label);
    const total = Number(r.headers.get("Content-Length") || 0);
    let b;
    if (said && r.body && total > 0) {
      const line = document.getElementById("viewer-status");
      const bar = document.getElementById("viewer-bar");
      const mb = function(n) { return (n / 1048576).toFixed(1); };
      const reader = r.body.getReader();
      const parts = [];
      let got = 0;
      for (;;) {
        const d = await reader.read();
        if (d.done) break;
        parts.push(d.value);
        got += d.value.length;
        if (line) line.textContent = said + " " + mb(got) + " of " + mb(total) + " MB";
        if (bar) {
          bar.max = total;
          bar.value = Math.min(got, total);
          bar.hidden = false;
        }
      }
      if (bar) bar.hidden = true;
      b = new Uint8Array(got);
      let at = 0;
      for (const part of parts) {
        b.set(part, at);
        at += part.length;
      }
    } else {
      b = new Uint8Array(await r.arrayBuffer());
    }
    const p = _malloc(b.length || 1);
    HEAPU8.set(b, p);
    HEAPU32[out >> 2] = p;
    HEAP32[len >> 2] = b.length;
    return 0;
  } catch (e) {
    return -1;
  }
});

// The JS is written without arrow functions: the C++ formatter would split `=>`.
EM_ASYNC_JS(double, ge_web_paint, (),
            { return await new Promise(function(done) { requestAnimationFrame(done); }); });

// The play bar told to the page, which lays its controls in the bar's row
// (hub/picture_buttons.cpp): whether it shows, its row's middle and its top, percent of the
// picture's height.
EM_JS(void, ge_web_bar, (int shown, double row, double over), {
  const o = {shown : shown != 0, row : row, over : over};
  dispatchEvent(new CustomEvent("playbar", {detail : o}));
});
// The share of the picture's width those controls take at the row's right end.
EM_JS(double, ge_web_room, (), { return Module.geRoom || 0; });
// How large the page shows the picture: its own pixels for one of the canvas's. 0 with no canvas.
EM_JS(double, ge_web_shown, (), {
  const c = document.getElementById("view");
  if (!c || !c.width || !c.height) return 0;
  return Math.min(c.clientWidth / c.width, c.clientHeight / c.height);
});

EM_JS(void, ge_web_say, (const char* line), {
  const t = Module.geInstead || UTF8ToString(line);
  const e = document.getElementById("viewer-status");
  if (e) e.textContent = t;
  if (t) console.log(t);
});

EM_JS(void, ge_web_following, (const char* name), {
  const t = UTF8ToString(name);
  document.documentElement.dataset.following = t;
  dispatchEvent(new CustomEvent("following", {detail : t}));
});

EM_JS(void, ge_web_tracking, (const char* state, int names), {
  const o = {auto : UTF8ToString(state), names : names != 0};
  dispatchEvent(new CustomEvent("tracking", {detail : o}));
});
EM_JS(char*, ge_web_follow, (), {
  const t = Module.geFollow;
  if (!t) return 0;
  Module.geFollow = null;
  const n = lengthBytesUTF8(t) + 1;
  const p = _malloc(n);
  stringToUTF8(t, p, n);
  return p;
});

EM_JS(void, ge_web_log, (const char* json),
      { dispatchEvent(new CustomEvent("gamelog", {detail : JSON.parse(UTF8ToString(json))})); });

EM_JS(void, ge_web_scores, (const char* record),
      { dispatchEvent(new CustomEvent("gamescores", {detail : UTF8ToString(record)})); });

EM_JS(char*, ge_web_fragment, (), {
  const t = decodeURIComponent(location.hash ? location.hash.substring(1) : "");
  const n = lengthBytesUTF8(t) + 1;
  const p = _malloc(n);
  stringToUTF8(t, p, n);
  return p;
});

EM_JS(void, ge_web_set_fragment, (const char* text), {
  const t = UTF8ToString(text);
  try {
    history.replaceState(null, "", location.pathname + location.search + (t ? "#" + t : ""));
  } catch (e) {
  }
});

// The visitor's config, and the lines the page sent (one a line): both a malloc'd string.
EM_JS(char*, ge_web_config, (), {
  const t = Module.geConfig || "";
  const n = lengthBytesUTF8(t) + 1;
  const p = _malloc(n);
  stringToUTF8(t, p, n);
  return p;
});
EM_JS(char*, ge_web_commands, (), {
  const sent = Module.geCommands || [];
  if (!sent.length) return 0;
  const t = sent.splice(0).join(String.fromCharCode(10));
  const n = lengthBytesUTF8(t) + 1;
  const p = _malloc(n);
  stringToUTF8(t, p, n);
  return p;
});
EM_JS(void, ge_web_ready, (int on), {
  if (Module.geReady) Module.geReady(on != 0);
});

EM_JS(int, ge_web_finer, (), { return Module.geFiner ? 1 : 0; });

EM_JS(int, ge_web_reloaded, (), {
  const n = performance.getEntriesByType ? performance.getEntriesByType("navigation") : [];
  return n.length && n[0].type == "reload" ? 1 : 0;
});

// The page's WebSockets, by number: each one's messages queued as they come, taken in order.
EM_JS(int, ge_web_ws_open, (const char* url), {
  if (!Module.geSockets) Module.geSockets = [];
  const s = {queue : [], state : 0, why : ""};
  try {
    s.ws = new WebSocket(UTF8ToString(url));
  } catch (e) {
    return -1;
  }
  s.ws.binaryType = "arraybuffer";
  s.ws.onopen = function() { s.state = 1; };
  s.ws.onclose = function(e) {
    s.state = 2;
    if (!s.why)
      s.why = e.reason || (e.wasClean ? "the other end closed it" : "the connection failed");
  };
  s.ws.onerror = function() { s.state = 2; };
  s.ws.onmessage = function(m) {
    if (m.data instanceof ArrayBuffer) s.queue.push(new Uint8Array(m.data));
  };
  Module.geSockets.push(s);
  return Module.geSockets.length - 1;
});

EM_JS(int, ge_web_ws_state, (int id), {
  const s = Module.geSockets && Module.geSockets[id];
  return s ? s.state : 2;
});

EM_JS(int, ge_web_ws_send, (int id, const uint8_t* data, int len), {
  const s = Module.geSockets && Module.geSockets[id];
  if (!s || s.state != 1) return 0;
  s.ws.send(HEAPU8.slice(data, data + len));
  return 1;
});

// The next message's length, or -1 when none is queued.
EM_JS(int, ge_web_ws_peek, (int id), {
  const s = Module.geSockets && Module.geSockets[id];
  return s && s.queue.length ? s.queue[0].length : -1;
});

EM_JS(void, ge_web_ws_take, (int id, uint8_t* out), {
  const s = Module.geSockets[id];
  HEAPU8.set(s.queue.shift(), out);
});

EM_JS(char*, ge_web_ws_why, (int id), {
  const s = Module.geSockets && Module.geSockets[id];
  const t = s ? s.why : "no such socket";
  const n = lengthBytesUTF8(t) + 1;
  const p = _malloc(n);
  stringToUTF8(t, p, n);
  return p;
});

EM_JS(void, ge_web_ws_close, (int id), {
  const s = Module.geSockets && Module.geSockets[id];
  if (s && s.ws) s.ws.close();
  if (s) s.state = 2;
});

// The page's WebTransport sessions, by number (docs/hub.md § Playing in a browser): datagrams
// both ways, those that come queued as they come (at most 512 waiting: the oldest go first, as a
// full socket's would) and taken in order. The certificate is trusted by its SHA-256 when one is
// given (64 hex digits: the endpoint's own, engine/webtransport/certificate.hpp).
EM_JS(int, ge_web_wt_open, (const char* url, const char* hash), {
  if (!Module.geSessions) Module.geSessions = [];
  const s = {queue : [], state : 0, why : ""};
  const opts = {};
  const hex = UTF8ToString(hash);
  if (hex.length == 64) {
    const v = new Uint8Array(32);
    for (let i = 0; i < 32; i++) v[i] = parseInt(hex.substr(i * 2, 2), 16);
    opts.serverCertificateHashes = [ {algorithm : "sha-256", value : v} ];
  }
  if (typeof WebTransport == "undefined") return -1;
  try {
    s.t = new WebTransport(UTF8ToString(url), opts);
  } catch (e) {
    return -1;
  }
  const gone = function(e) {
    s.state = 2;
    if (!s.why) s.why = e ? String(e.message || e) : "the session closed";
  };
  s.t.ready
      .then(function() {
        s.state = 1;
        s.w = s.t.datagrams.writable.getWriter();
        const r = s.t.datagrams.readable.getReader();
        const pump = function() {
          r.read()
              .then(function(d) {
                if (d.done) return;
                if (s.queue.length >= 512) s.queue.shift();
                s.queue.push(d.value);
                pump();
              })
              .catch(gone);
        };
        pump();
      })
      .catch(gone);
  s.t.closed.then(function() { gone(null); }).catch(gone);
  Module.geSessions.push(s);
  return Module.geSessions.length - 1;
});

EM_JS(int, ge_web_wt_state, (int id), {
  const s = Module.geSessions && Module.geSessions[id];
  return s ? s.state : 2;
});

EM_JS(int, ge_web_wt_send, (int id, const uint8_t* data, int len), {
  const s = Module.geSessions && Module.geSessions[id];
  if (!s || s.state != 1) return 0;
  s.w.write(HEAPU8.slice(data, data + len)).catch(function(){});
  return 1;
});

// The next datagram's length, or -1 when none is queued.
EM_JS(int, ge_web_wt_peek, (int id), {
  const s = Module.geSessions && Module.geSessions[id];
  return s && s.queue.length ? s.queue[0].length : -1;
});

EM_JS(void, ge_web_wt_take, (int id, uint8_t* out), {
  const s = Module.geSessions[id];
  HEAPU8.set(s.queue.shift(), out);
});

EM_JS(void, ge_web_wt_close, (int id), {
  const s = Module.geSessions && Module.geSessions[id];
  if (s && s.t && s.state != 2) s.t.close();
  if (s) {
    s.state = 2;
    if (!s.why) s.why = "closed by the page";
  }
});

// Why the session closed, in a malloc'd string ("" while it is open).
EM_JS(char*, ge_web_wt_why, (int id), {
  const s = Module.geSessions && Module.geSessions[id];
  const t = s ? s.why : "no such session";
  const n = lengthBytesUTF8(t) + 1;
  const p = _malloc(n);
  stringToUTF8(t, p, n);
  return p;
});

// The canvas takes the size the page asks for in its `data-w` and `data-h`; 1 when that is new.
EM_JS(int, ge_web_fit, (const char* selector), {
  const c = document.querySelector(UTF8ToString(selector));
  const w = c ? Number(c.dataset.w) : 0;
  const h = c ? Number(c.dataset.h) : 0;
  if (!w || !h || (c.width == w && c.height == h)) return 0;
  c.width = w;
  c.height = h;
  return 1;
});

// The canvas's pointer hidden or given back by a class, and one rule for it, so going full screen
// or leaving it needs no word from the viewer. 0 when there is no such canvas.
EM_JS(int, ge_web_pointer, (const char* selector, int shown), {
  const c = document.querySelector(UTF8ToString(selector));
  if (!c) return 0;
  if (!Module.gePointerRule) {
    const rule = document.createElement("style");
    rule.textContent = ".ge-no-pointer,:fullscreen:has(.ge-no-pointer){cursor:none!important}";
    document.head.appendChild(rule);
    Module.gePointerRule = rule;
  }
  c.classList.toggle("ge-no-pointer", !shown);
  return 1;
});

// The canvas's keys, buttons, wheel and pointer, gathered by listeners set on the first call and
// kept in `Module.geIn`: keys by the keyboard's scancode (the USB HID usage the platform layer uses
// too) as they go down and up, the pointer in the canvas's pixels, the mouse's movement while the
// pointer is locked to the canvas (`play`: a click locks it, Escape lets it go). A click focuses
// the canvas, so its keys never scroll the page; losing the focus lets every key and button go. The
// JS keeps to what the C++ formatter leaves alone: no `===`, no regular expressions, no `=>`.
EM_JS(int, ge_web_attach, (const char* selector, int play), {
  const c = document.querySelector(UTF8ToString(selector));
  if (!c) return 0;
  if (c.geInput) {
    if (play) c.geInput.play = 1;
    return 1;
  }
  const g = {
    keys : [],
    ev : [],
    down : {},
    x : -1,
    y : -1,
    b : 0,
    bm : 0,
    mx : 0,
    my : 0,
    wh : 0,
    play : play
  };
  const codes = {
    Enter : 40,
    Escape : 41,
    Backspace : 42,
    Tab : 43,
    Space : 44,
    Minus : 45,
    Equal : 46,
    BracketLeft : 47,
    BracketRight : 48,
    Backslash : 49,
    Semicolon : 51,
    Quote : 52,
    Backquote : 53,
    Comma : 54,
    Period : 55,
    Slash : 56,
    Pause : 72,
    Insert : 73,
    Home : 74,
    PageUp : 75,
    Delete : 76,
    End : 77,
    PageDown : 78,
    ArrowRight : 79,
    ArrowLeft : 80,
    ArrowDown : 81,
    ArrowUp : 82,
    ControlLeft : 224,
    ShiftLeft : 225,
    AltLeft : 226,
    ControlRight : 228,
    ShiftRight : 229,
    AltRight : 230
  };
  const code_of = function(e) {
    let k = codes[e.code];
    const n = e.code.length;
    if (!k && n == 4 && e.code.indexOf("Key") == 0) k = e.code.charCodeAt(3) - 61;
    if (!k && n == 6 && e.code.indexOf("Digit") == 0) k = 30 + (e.code.charCodeAt(5) - 39) % 10;
    if (!k && n >= 2 && n <= 3 && e.code.charAt(0) == "F") {
      const f = Number(e.code.substring(1));
      if (f >= 1 && f <= 12) k = 57 + f;
    }
    return k || 0;
  };
  c.tabIndex = 0;
  c.addEventListener(
      "keydown", function(e) {
        const k = code_of(e);
        if (!k) return;
        e.preventDefault();
        if (e.repeat) return;
        g.keys.push(k);
        g.ev.push(k + 65536);
        g.down[k] = 1;
      });
  c.addEventListener(
      "keyup", function(e) {
        const k = code_of(e);
        if (!k) return;
        e.preventDefault();
        g.ev.push(k);
        delete g.down[k];
      });
  c.addEventListener(
      "blur", function() {
        for (const k in g.down) g.ev.push(Number(k));
        g.down = {};
        g.bm = 0;
      });
  const at = function(e) {
    const r = c.getBoundingClientRect();
    g.x = (e.clientX - r.left) * c.width / r.width;
    g.y = (e.clientY - r.top) * c.height / r.height;
    if (document.pointerLockElement == c) {
      g.mx += e.movementX || 0;
      g.my += e.movementY || 0;
    }
  };
  c.addEventListener("pointermove", at);
  c.addEventListener(
      "pointerdown", function(e) {
        clearTimeout(g.lifted);
        at(e);
        g.b = 1;
        c.focus();
        if (g.play && e.pointerType != "touch" && document.pointerLockElement != c &&
            c.requestPointerLock) {
          const p = c.requestPointerLock();
          if (p && p.catch) p.catch(function(){});
        }
      });
  window.addEventListener("pointerup", function() { g.b = 0; });
  // A lifted finger leaves at once, before the game has looked: its place stays a while, so a tap
  // brings the play bar up as a moved mouse does.
  c.addEventListener(
      "pointerleave", function(e) {
        if (g.b) return;
        const gone = function() { g.x = g.y = -1; };
        if (e.pointerType == "touch")
          g.lifted = setTimeout(gone, 2500);
        else
          gone();
      });
  c.addEventListener(
      "mousedown", function(e) {
        if (e.button < 5) g.bm |= 1 << e.button;
      });
  window.addEventListener(
      "mouseup", function(e) {
        if (e.button < 5) g.bm &= ~(1 << e.button);
      });
  c.addEventListener("contextmenu", function(e) { e.preventDefault(); });
  c.addEventListener("wheel",
                     function(e) {
                       if (!g.play) return;
                       e.preventDefault();
                       if (e.deltaY) g.wh += e.deltaY > 0 ? -1 : 1;
                     },
                     {passive : false});
  // A finger on the canvas: its id, phase (0 down, 1 moved, 2 lifted) and place (0..1 of the
  // canvas), four numbers each, for a game played by touch (input/touch.hpp).
  g.touch = [];
  const touched = function(e, phase) {
    if (!g.play) return;
    e.preventDefault();
    const r = c.getBoundingClientRect();
    for (let i = 0; i < e.changedTouches.length; i++) {
      const t = e.changedTouches[i];
      g.touch.push(t.identifier & 65535, phase, (t.clientX - r.left) / r.width,
                   (t.clientY - r.top) / r.height);
    }
  };
  c.addEventListener("touchstart", function(e) { touched(e, 0); }, {passive : false});
  c.addEventListener("touchmove", function(e) { touched(e, 1); }, {passive : false});
  c.addEventListener("touchend", function(e) { touched(e, 2); }, {passive : false});
  c.addEventListener("touchcancel", function(e) { touched(e, 2); }, {passive : false});
  if (play) c.style.touchAction = "none";
  c.geInput = g;
  Module.geIn = g;
  return 1;
});

// The fingers' changes since the last call into `out` (four numbers each: id, phase, x, y; at most
// `most` changes); the count.
EM_JS(int, ge_web_touches, (float* out, int most), {
  const g = Module.geIn;
  if (!g || !g.touch) return 0;
  const n = Math.min(g.touch.length / 4, most);
  for (let i = 0; i < 4 * n; i++) HEAPF32[(out >> 2) + i] = g.touch[i];
  g.touch = g.touch.slice(4 * n);
  return n;
});

// The keys that went down since the last call into `keys` (at most `most`) and the pointer into
// `xyb` (x, y, a button held); the count.
EM_JS(int, ge_web_input, (int* keys, int most, float* xyb), {
  const g = Module.geIn;
  const n = Math.min(g.keys.length, most);
  for (let i = 0; i < n; i++) HEAP32[(keys >> 2) + i] = g.keys[i];
  g.keys = [];
  g.ev = [];
  HEAPF32[xyb >> 2] = g.x;
  HEAPF32[(xyb >> 2) + 1] = g.y;
  HEAPF32[(xyb >> 2) + 2] = g.b;
  return n;
});

// The keys' downs and ups since the last call into `ev` (the scancode, plus 65536 for a down; at
// most `most`) and the mouse into `m` (movement x and y, wheel notches, the buttons' bits, whether
// the pointer is locked); the count.
EM_JS(int, ge_web_play, (int* ev, int most, float* m), {
  const g = Module.geIn;
  const n = Math.min(g.ev.length, most);
  for (let i = 0; i < n; i++) HEAP32[(ev >> 2) + i] = g.ev[i];
  g.ev = g.ev.slice(n);
  g.keys = [];
  HEAPF32[m >> 2] = g.mx;
  HEAPF32[(m >> 2) + 1] = g.my;
  HEAPF32[(m >> 2) + 2] = g.wh;
  HEAPF32[(m >> 2) + 3] = g.bm;
  HEAPF32[(m >> 2) + 4] =
      document.pointerLockElement && document.pointerLockElement.geInput == g ? 1 : 0;
  g.mx = g.my = g.wh = 0;
  return n;
});

}  // namespace

namespace {
constexpr ge::input::DeviceId kTouchScreen = 1;  // the page's touch screen, its one device
}  // namespace

namespace ge::web {

void take_input(const char* selector, PageInput& out) {
  out = {};
  if (!ge_web_attach(selector, 0)) return;
  int keys[64];
  float xyb[3] = {-1, -1, 0};
  const int n = ge_web_input(keys, 64, xyb);
  out.pressed.assign(keys, keys + n);
  out.x = xyb[0];
  out.y = xyb[1];
  out.button = xyb[2] != 0;
}

bool take_play_input(const char* selector, ge::input::InputState& s) {
  ge::input::begin_frame(s);
  if (!ge_web_attach(selector, 1)) return false;
  int ev[128];
  float m[5] = {0, 0, 0, 0, 0};
  const int n = ge_web_play(ev, 128, m);
  for (int i = 0; i < n; i++) {
    const int code = ev[i] & 0xffff;
    const bool down = ev[i] >= 65536;
    if (code <= 0 || code >= ge::input::kKeys) continue;
    const auto k = static_cast<size_t>(code);
    if (down && !s.keys_held[k]) s.keys_pressed[k] = true;
    if (!down && s.keys_held[k]) s.keys_released[k] = true;
    s.keys_held[k] = down;
  }
  s.mouse.dx += m[0];
  s.mouse.dy += m[1];
  s.mouse.raw = true;
  s.mouse.wheel_y += m[2];
  const auto bits = static_cast<uint64_t>(m[3]);
  ge::input::Edges64& b = s.mouse.buttons;
  b.pressed = bits & ~b.held;
  b.released = b.held & ~bits;
  b.held = bits;
  float t[4 * 32];
  const int touches = ge_web_touches(t, 32);
  for (int i = 0; i < touches; i++) {
    const float* f = t + 4 * i;
    const auto phase = static_cast<ge::input::TouchPhase>(static_cast<int>(f[1]));
    ge::input::apply(s,
                     ge::input::touch_event(0, kTouchScreen, ge::input::EventType::touch,
                                            static_cast<uint16_t>(f[0]), phase, f[2], f[3]),
                     {});
  }
  return m[4] != 0;
}

int ws_open(const std::string& url) { return ge_web_ws_open(url.c_str()); }

WsState ws_state(int socket) {
  const int s = ge_web_ws_state(socket);
  return s == 0 ? WsState::connecting : s == 1 ? WsState::open : WsState::closed;
}

bool ws_send(int socket, std::span<const uint8_t> msg) {
  return ge_web_ws_send(socket, msg.data(), static_cast<int>(msg.size())) != 0;
}

bool ws_take(int socket, std::vector<uint8_t>& msg) {
  const int n = ge_web_ws_peek(socket);
  if (n < 0) return false;
  msg.resize(static_cast<size_t>(n));
  ge_web_ws_take(socket, msg.data());
  return true;
}

std::string page_fragment() {
  char* p = ge_web_fragment();
  std::string text = p;
  std::free(p);
  return text;
}

void set_page_fragment(const std::string& text) { ge_web_set_fragment(text.c_str()); }

std::string page_config() {
  char* p = ge_web_config();
  std::string text = p;
  std::free(p);
  return text;
}

std::vector<std::string> page_commands() {
  std::vector<std::string> out;
  char* p = ge_web_commands();
  if (p == nullptr) return out;
  std::string_view left = p;
  while (!left.empty()) {
    const size_t end = left.find('\n');
    if (end != 0) out.emplace_back(left.substr(0, end));
    left.remove_prefix(end == std::string_view::npos ? left.size() : end + 1);
  }
  std::free(p);
  return out;
}

void show_ready(bool ready) { ge_web_ready(ready ? 1 : 0); }

bool page_finer() { return ge_web_finer() != 0; }

bool page_reloaded() { return ge_web_reloaded() != 0; }

std::string ws_why(int socket) {
  char* p = ge_web_ws_why(socket);
  std::string why = p;
  std::free(p);
  return why;
}

void ws_close(int socket) { ge_web_ws_close(socket); }

int wt_open(const std::string& url, const std::string& cert_hash) {
  return ge_web_wt_open(net::with_pieces(url).c_str(), cert_hash.c_str());
}

WtState wt_state(int session) {
  const int s = ge_web_wt_state(session);
  return s == 0 ? WtState::connecting : s == 1 ? WtState::open : WtState::closed;
}

bool wt_send(int session, std::span<const uint8_t> datagram) {
  return ge_web_wt_send(session, datagram.data(), static_cast<int>(datagram.size())) != 0;
}

bool wt_take(int session, std::vector<uint8_t>& datagram) {
  const int n = ge_web_wt_peek(session);
  if (n < 0) return false;
  datagram.resize(static_cast<size_t>(n));
  ge_web_wt_take(session, datagram.data());
  return true;
}

void wt_close(int session) { ge_web_wt_close(session); }

std::string wt_why(int session) {
  char* p = ge_web_wt_why(session);
  std::string why = p;
  std::free(p);
  return why;
}

namespace {

// webtransport's kMaxDatagram (webtransport/endpoint.hpp), whose library a page does not link.
constexpr size_t kSessionDatagram = 1150;

// The session (or the WebSocket) and the address its datagrams are reported from.
struct PipeEnd {
  int session = -1;
  net::Address peer;
  bool socket = false;  // a WebSocket's messages, not a session's datagrams
  // A session's datagrams too big for it, out and in (a WebSocket's message is any size).
  net::PieceSplit out{kSessionDatagram};
  net::PieceJoin in;
};

bool pipe_send(void* ctx, const net::Address&, const uint8_t* data, size_t size) {
  PipeEnd& end = *static_cast<PipeEnd*>(ctx);
  if (end.socket) return ge_web_ws_send(end.session, data, static_cast<int>(size)) != 0;
  return net::split_send(end.out, data, size, [&end](const uint8_t* d, size_t n) {
    return ge_web_wt_send(end.session, d, static_cast<int>(n)) != 0;
  });
}

int pipe_receive(void* ctx, uint8_t* buffer, size_t capacity, net::Address& from) {
  PipeEnd& end = *static_cast<PipeEnd*>(ctx);
  std::vector<uint8_t> came, whole;
  while (end.socket ? ws_take(end.session, came) : wt_take(end.session, came)) {
    if (end.socket)
      whole.swap(came);
    else if (!net::join_piece(end.in, came.data(), came.size(), whole))
      continue;                             // its other half is still to come
    if (whole.size() > capacity) continue;  // too big for the caller: dropped
    std::copy(whole.begin(), whole.end(), buffer);
    from = end.peer;
    return static_cast<int>(whole.size());
  }
  return -1;
}

net::DatagramPipe pipe_over(int id, const net::Address& peer, bool socket) {
  // One end a session or a socket, kept for the page's life (a page opens a handful at most).
  static std::vector<std::unique_ptr<PipeEnd>> ends;
  ends.push_back(std::make_unique<PipeEnd>());
  ends.back()->session = id;
  ends.back()->peer = peer;
  ends.back()->socket = socket;
  net::DatagramPipe p;
  p.send = pipe_send;
  p.receive = pipe_receive;
  p.ctx = ends.back().get();
  return p;
}

}  // namespace

net::DatagramPipe wt_pipe(int session, const net::Address& peer) {
  return pipe_over(session, peer, false);
}

net::DatagramPipe ws_pipe(int socket, const net::Address& peer) {
  return pipe_over(socket, peer, true);
}

bool fetch_bytes(const std::string& url, std::vector<uint8_t>& out, std::string& error,
                 const std::string& progress) {
  uint8_t* data = nullptr;
  int len = 0;
  const int status = ge_web_fetch(url.c_str(), &data, &len, progress.c_str());
  if (status != 0) {
    error = status < 0 ? "the hub did not answer for " + url
                       : "the hub answered " + std::to_string(status) + " for " + url;
    return false;
  }
  // A locked file is opened where it lies, before the copy: never twice in memory.
  size_t at = 0, size = static_cast<size_t>(len);
  const bool ok = unlock(data, at, size, error);
  if (ok) out.assign(data + at, data + at + size);
  std::free(data);
  return ok;
}

namespace {

// The bar and the page's controls, once a paint: the page hears only of a change. A bar not drawn
// for a few paints running is gone (a frame may be skipped while a map's pictures change).
void meet_play_bar() {
  constexpr int kGone = 3;
  static bool told = false;
  static float row = 0, over = 0;
  static int without = 0;
  ui::PlayBarPage& p = ui::play_bar_page();
  p.keep = static_cast<float>(ge_web_room());
  p.shown = static_cast<float>(ge_web_shown());
  without = p.drawn ? 0 : without + 1;
  p.drawn = false;
  const bool shown = without == 0 || (told && without < kGone);
  if (shown == told && (!shown || (p.row == row && p.over == over))) return;
  told = shown, row = p.row, over = p.over;
  ge_web_bar(shown ? 1 : 0, 100.0 * static_cast<double>(row), 100.0 * static_cast<double>(over));
}

}  // namespace

double next_frame() {
  meet_play_bar();
  return ge_web_paint();
}

void canvas_size(const char* selector, uint32_t& width, uint32_t& height) {
  ge_web_fit(selector);
  int w = 0, h = 0;
  emscripten_get_canvas_element_size(selector, &w, &h);
  width = static_cast<uint32_t>(w > 0 ? w : 0);
  height = static_cast<uint32_t>(h > 0 ? h : 0);
}

bool canvas_resized(const char* selector, uint32_t& width, uint32_t& height) {
  if (ge_web_fit(selector) == 0) return false;
  canvas_size(selector, width, height);
  return true;
}

void show_pointer(const char* selector, bool shown) {
  static bool told = true;
  if (shown == told) return;
  if (ge_web_pointer(selector, shown ? 1 : 0) != 0) told = shown;
}

void say(const std::string& line) { ge_web_say(line.c_str()); }

void page_following(const std::string& name) {
  static std::string told;
  if (name == told) return;
  told = name;
  ge_web_following(hex_of(name).c_str());  // a classic name is no UTF-8
}

void page_auto_track(AutoTrack state, bool names) {
  static AutoTrack told = AutoTrack::none;
  static bool told_names = false;
  if (state == told && names == told_names) return;
  told = state, told_names = names;
  ge_web_tracking(state == AutoTrack::on    ? "on"
                  : state == AutoTrack::off ? "off"
                                            : "none",
                  names ? 1 : 0);
}

FollowAsk page_follow() {
  char* const p = ge_web_follow();
  if (p == nullptr) return {};
  FollowAsk a = read_follow_ask(p);
  std::free(p);
  return a;
}

void show_log(MatchLog& log) {
  std::string change;
  if (log.take(change)) ge_web_log(change.c_str());
}

void page_scores(const net::Status& s) {
  static std::string told;
  net::Status said = s;
  said.time_left_s = -1;  // the board has no clock: a second gone is no change
  std::string bytes(kScoresRecord, '\0');
  bytes.resize(net::status_write(said, reinterpret_cast<uint8_t*>(bytes.data()), bytes.size()));
  if (bytes == told) return;
  told = bytes;
  ge_web_scores(hex_of(bytes).c_str());
}

}  // namespace ge::web
