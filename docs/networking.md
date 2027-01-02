# Networking

How games on this engine play together over a network: the design `engine/net` is built to,
the decisions behind it, and the order it was built in (`docs/goals.md` M17). It is built and the games play over it; still open
is Fall Line's own multiplayer (M17k).

## What a game asks of the network

The engine serves every kind of multiplayer game a game on it may be, so the design starts from
the shapes those games take, not from one of them:

| Shape | Typical game | Players | Transport | Who decides | What crosses the wire |
| --- | --- | --- | --- | --- | --- |
| **Fast action** | an arena shooter, a survival sandbox, an open-world crime game | 2–32 a server | UDP | the server | the inputs up, snapshots (deltas) down; the client predicts its own body and interpolates everyone else |
| **Racing** | a circuit racer, a downhill race, a free ride on one mountain | 2–32 | UDP | the server (or the host) | the same as fast action; the field's standings are the server's |
| **Action RPG** | a dungeon crawler with a party | 2–8 a game | TCP or UDP | the server | commands up, world events down, reliable and ordered; little prediction |
| **Persistent world** | an MMO zone, a survival server that runs for weeks | up to the game's max a session, many sessions | TCP or UDP | a dedicated server | commands up, what is near you down (interest), the world saved to disk |
| **Turns and lockstep** | a 4X strategy game, an RTS | 2–8 | TCP or UDP | nobody: every peer runs the same deterministic step | inputs (orders) only, a turn at a time; a digest to catch a desync |
| **Rollback** | a short race or a fight between few players | 2–4 | UDP | every peer, predicted and corrected | inputs only; a peer rolls back and resimulates when a late input arrives |

What every one of them needs, and so what the engine owns:

- **A link**: send datagrams to an address and receive them, over a real UDP socket, a TCP stream
  or a simulated network, behind one interface.
- **Connections**: a handshake that a spoofed address cannot complete, keepalives, a timeout,
  a clean disconnect, and a game-set maximum of peers (at most 32).
- **Channels**: unreliable (a snapshot, a voice frame), sequenced (only the newest counts: an
  input), reliable and ordered (chat, a lobby change, an order in a turn).
- **Numbers**: round-trip time, jitter, packet loss, bandwidth each way, resends; on every link,
  every second, for the HUD's ping and for the tools.
- **Sessions round the game**: a lobby (players, ready, teams, the game's settings), chat (to
  all, to a team, privately), a scoreboard's pings, kicking, reconnecting.
- **Reaching a host**: open a port on the router (UPnP, NAT-PMP/PCP), learn the public address
  (STUN), punch through two NATs, relay when nothing else works, find a game on the LAN.
- **Replication**: the server-authoritative model (snapshots, deltas, prediction,
  interpolation, lag compensation, interest) and the lockstep model (inputs, turns, digests,
  rollback). The engine's determinism (G1) is what makes lockstep and rollback cheap here: two
  machines running the same step on the same inputs get the same bits.
- **Voice**: capture, encode (Opus), send unreliably, a jitter buffer, loss concealment, mixed
  into the synth; to all, a team, one player, or by distance.
- **Accounts**: sign up and log in (a password hashed with Argon2id, or a store's sign-in linked
  to it), a session token the game's hosts trust, a friends list with requests, presence (online,
  in a lobby, in a game) and invites to a lobby. They need a service that keeps them: the
  engine ships it as an executable built from this tree (`ge-service`: accounts, friends,
  presence, the matchmaker that signs connect tokens, the rendezvous and the relay), which a
  game's owner runs on a server of their own; nothing is hosted for them, and its keys come
  from the environment, never the tree (M17j).
- **Tools**: everything above is verified headless, on a GPU-less Linux machine, by a simulated
  network and by labs and `ge` commands that read what crossed the wire.

## The layers

```
games/<game>/net          what this game replicates, its messages, its lobby's settings
        │
engine/net/replicate      snapshots and deltas, prediction, interpolation, interest, rewind;
engine/net/lockstep       turns, input delay, desync digests, rollback (M17g)
        │
engine/net/voice          the gate, Opus frames, the host's relay by route, the jitter buffer,
                          the mix onto the synth's streams (M17h)
engine/net/session        lobby, teams, chat, private messages, the player list, kicks,
                          reconnecting by token; discovery: finding a game on the LAN (M17d)
engine/net/reach          STUN, the rendezvous, hole punching, the relay (M17e1);
engine/net/portmap        a port opened on the router: PCP, NAT-PMP, UPnP IGD (M17e2)
engine/net/guard          input checks, interest, replay audits, cheat flags, reports (M17l)
engine/net/stress         load, soak, chaos scripts, ramps to the breaking point, fuzzing (M17m)
        │
engine/net  node          connections: handshake, keepalive, timeout, peers up to 32;
                          connect tokens, sealed packets, the replay window, flood guards (M17i)
            token, crypto the matchmaker's connect tokens; AEAD and key derivation (M17i)
            channel       unreliable, sequenced, reliable-ordered messages; acks; resends;
                          big messages in pieces, priorities, the send budget
            packet        the wire format: header, acks, messages; decoded for the tools
            transport     one interface over a UDP socket, a TCP stream, a simulated network
            sim_network   the simulated network: every packet's fate off a seeded stream
            conditions    latency, jitter, loss and its bursts, duplicates, reorder, bandwidth
            capture       pcap files any packet tool opens, read back by `ge net`
            udp_socket    the OS's UDP sockets (POSIX and Winsock)
            tcp_socket    the OS's TCP sockets, carrying the packets as length-prefixed frames
            local_pipe    a byte stream to another program on the machine (a Unix domain
                          socket, a Windows named pipe): the Discord app's IPC
            os_socket     the socket shim both share: the only file that includes the OS's headers
            address, wire IPv4, IPv6 and simulated addresses; the byte writer and reader
        │
engine/core               the seeded stream, output
```

Everything in `engine/net` is generic: it speaks of peers, channels, messages, teams and
snapshots, never of a skier. A game's half (what it replicates, its message ids, its lobby's
settings) lives in `games/<game>/net/`. A genre's shared half (a racing field's standings over
the wire) would be a plugin's.

## Decisions

| Part | Decision | Why |
| --- | --- | --- |
| Own protocol or a library | Our own, small, over UDP | The pieces are small and well understood (one header of acks, three channel kinds, a challenge handshake); a library (ENet, GameNetworkingSockets, yojimbo) brings its own allocator, threads, clock and logging, none of which a deterministic simulated network can drive. Ours runs on a virtual clock, so the same seed is the same packets, and every lab is a determinism test |
| UDP and TCP | UDP is the default; a TCP transport carries the same packets as frames (a 16-bit length, then the bytes) on one stream a peer (M17c) | A fast game cannot wait for a lost packet's resend; a turn-based game, a chat-heavy world or a network that blocks UDP can. The layers above the transport do not care which: over a stream the acks and channels still run, and simply never see a loss, only the late packets head-of-line blocking makes |
| The clock | The caller passes `now_us` into every call; nothing in `engine/net` reads a clock | The simulated network runs on a virtual clock and a real game on the frame's; the same code, and a test is exact |
| Randomness | Salts and the simulated network's fates come from `core::Rng` streams the caller seeds; a real game seeds them from the OS's entropy (`os_entropy`) | A simulated session replays to the bit; a real one is not guessable |
| Allocation | Fixed-capacity rings sized at create time (peers, the sent-packet ring, the reliable windows) | Nothing allocates in `node_update` once a node is made (G2) |
| Packet size | At most 1200 bytes on the wire (`kMaxPacket`) | Fits the smallest MTU on the paths games use (IPv6's 1280 less its headers) with no fragmentation by IP; bigger messages are sent in pieces by the engine (M17c) |
| Big messages | Only on a reliable channel configured for them (`ChannelConfig::largest`, up to 64 KB): pieces of one packet each, reliable messages of their own with a "more follows" bit, joined in order and delivered once; queued all together or refused | The reliable channel already delivers once and in order, so joining is appending, with no fragment ids or timers of its own. An unreliable message bigger than a packet would be lost whenever any piece was: a snapshot that big is a delta's job (M17f) |
| Priority and budget | Each channel has a priority; a connection may have a send budget (kbit/s, a token bucket of 50 ms). Higher priorities ride first; with the bucket empty only acks and keepalives go, reliable messages wait and loose ones are dropped at the flush's end | A map download must not starve the inputs, and a server with 32 clients must keep each inside what its link carries. With every priority equal the order is the order queued |
| Acks | Every payload carries its sequence, the newest sequence received and 32 bits of the ones before it | One packet's loss is told by the next few, with no ack packets of their own; the round-trip time comes off the same acks |
| When an ack goes (M17t) | An ack rides whatever packet goes next. Only a packet that carried a reliable message is acked at the next flush, on a packet with no message when there is nothing else; any other ack waits up to `ChannelConfig::ack_delay_us` (100 ms) for a packet to ride, or until 16 packets wait. A packet whose newest ack waited a millisecond or more says for how long (two or three bytes), and the round trip leaves that out | An end that answers every packet at once answers the other end's answers too: two idle ends then trade a packet a flush for ever (4.3 kB/s each way at a 4 ms pump, where ten keepalives a second cost 0.2). Nobody waits on a loose message's ack, so it can ride the next snapshot, input or keepalive; a reliable message's sender does wait, so that one goes at once. The hold told keeps the round trip true though an ack rides a keepalive 100 ms later or the next snapshot 50 ms later (a ping reads the link, not the other end's send rate); the resend timeout reads reliable packets' samples with the hold left in, since it must outlast the other end's turnaround |
| Reliability | Per message, not per packet: a reliable message rides in packets until one carrying it is acked, resent once a round trip has passed | The newest data goes in every packet; nothing waits behind a lost packet but the reliable messages it carried |
| Handshake | Request → challenge (a cookie only the host can make) → response → accept, all packets padded to the request's size | A spoofed address never gets past the challenge, the host keeps no state for it, and a reply is never bigger than the request (no amplification). Cookies, salts and a player's seat token are keyed BLAKE2b off the OS's random source on a real socket (`secret_seed`, `secret_hash`), so holding one tells nothing of another's |
| Peers | A node is both host and client: it may accept and it may connect (`NodeConfig`) | Client-server, a listen server and a peer-to-peer mesh (lockstep, rollback) are the same code; the game sets the maximum, 1 to 32 |
| Encryption | XChaCha20-Poly1305 (Monocypher) over every packet after the handshake, with session keys from a connect token the matchmaker seals under a key derived per host (M17i); off on a LAN and in the plain labs | A LAN game and the labs need none; an internet game does. A per-host key means a host that leaks it leaks only its own games. Keys come from the environment or GitHub secrets, never the tree |
| Capture format | pcap (libpcap's format) with IPv4/UDP headers made up for simulated addresses | Every packet tool opens it, and `ge net` decodes our protocol inside it |
| Accounts | Our own service executable, self-hosted, over the same transport (reliable channel over TCP or UDP); passwords stored only as Argon2id hashes; a login returns a signed session token a game host checks without asking the service | One account and one friends list across every store and desktop; testable headless in the container against the simulated network |
| Sessions | A layer over a node's reliable channel (`session.hpp`): the host's process seats players and holds every rule, a client asks and mirrors; a player is a SEAT, not a peer slot, with a 64-bit token to come back to it | A dropped player keeps their seat, name, team and readiness for `reconnect_us`, and the roster survives a new peer slot; the host being the one authority is what makes the rules (rate limits, team caps, kicks) hold, and what an anti-cheat later trusts (M17l) |
| Who leads | The host's own player on a listen server; otherwise the first seated, then the longest-seated present player | A dedicated server has no player of its own, and a lobby still needs someone to pick the map and start |
| LAN discovery | Its own UDP socket on a port the game fixes: a broadcast probe (64 bytes), each host's advert (never bigger than the probe) | A node's port need not be known in advance, a probe never reaches a node, and discovery cannot amplify traffic at a third party |
| Voice codec | Opus (BSD-licensed), 48 kHz like the synth, 20 ms frames, in-band FEC | The standard for voice at 16–32 kbit/s; loss concealment built in |
| NAT | UPnP IGD and NAT-PMP/PCP to open a port, STUN to learn the public address, hole punching through a rendezvous, a relay last | No hosted service: the rendezvous and the relay are executables built from this tree that a game's owner runs (G5: GitHub hosts only code and releases) |

## The wire (M17a)

Every packet starts with the game's 32-bit protocol id (its name and version hashed: two builds
that cannot play together drop each other's packets) and a type byte. All integers are little
endian; `engine/net/wire.hpp` writes and reads them.

| Type | Body | Sent by |
| --- | --- | --- |
| `request` | the client's salt, then zeros to 1200 bytes | a node connecting |
| `challenge` | the client's salt, the host's cookie (a keyed hash of the client's address, salt and the host's secret) | the host, stateless |
| `response` | the client's salt, the cookie, zeros to 1200 bytes | the node connecting |
| `accept` | the client's salt, the session key (the two salts mixed), the slot, the maximum | the host |
| `deny` | the client's salt, the reason (`full`, `closed`) | the host |
| `payload` | the session tag (the session key's low 32 bits), sequence (16 bits), ack, ack bits (32), then messages: 17 bytes before the first | both, once connected |
| `disconnect` | the session key | either, three times |

A message inside a payload is its channel byte (the channel in the low bits; the top bit set
when a 16-bit id follows, as on a sequenced or reliable channel; the next bit set on a big
message's piece when more pieces follow; the third set on the packet's last message), the id, its
length (a varint) and its bytes. The packet's last message has no length: it runs to the end of
the packet (or to the tag, sealed). A payload with no messages is a keepalive or an ack sent
alone. Any payload may carry the hold between its header and its messages: the byte `0x1f` (no
channel's) and a varint, how long its sender had held the newest packet it acks, in units of
100 µs; it is written when the ack waited a millisecond or more and the packet has room. `describe_packet` decodes any packet into one line for the tools.

The round-trip time is smoothed as TCP does (RFC 6298: SRTT and RTTVAR, gains 1/8 and 1/4) off
each acked packet's send time; loss is the share of the packets sent over the last window that
were never acked once they were older than a round trip and its spread.

## Sessions (M17d)

A session runs on one reliable channel the game gives it (`SessionConfig::channel`); the game
reads the node's events after the session and skips that channel. Its messages are stated once
in `engine/net/session_wire.hpp`: a client's `hello` (its token, its name), `ready`, `team`,
`chat`, `kick`, `start`, `back` and `settings`, and the host's `welcome` (the seat, the token,
the lobby's size, the phase), `player` (a seat's state and why it is sent: joined, rejoined,
away, changed, or a snapshot for a new client), `gone`, `pings`, `chat`, `settings`, `phase`,
`kicked` and `refused` (what was asked, and why not).

| Rule | What the host does |
| --- | --- |
| Seats | A hello without a token takes the lowest free seat and a fresh token; one with a token comes back to its seat. A full lobby, a started game (unless `join_in_progress`) and a banned token or address are refused, and the peer is let go once the refusal is acked |
| Away | A peer that times out leaves its seat away (unready) for `reconnect_us`, then frees it; a peer that disconnects frees it at once |
| Teams | `team_count` teams of at most `team_size`; a new player joins the smallest; a move into a full team, or once the game has started, is refused |
| Start and return | Only the leader; start needs `min_players` present and, with `need_ready`, everyone ready; return makes everyone unready |
| Chat | Control bytes become spaces; a line is cut at `chat_max` bytes on a UTF-8 boundary; each player's bucket holds `chat_burst` lines and gains one every `chat_refill_us`; a team line reaches the team, a direct line its target, a nearby line (proximity chat) whoever the game's `SessionConfig::hears` says is in earshot of the sender (refused `no_nearby` in a session with none), and every line comes back to its sender |
| Kick | Only the leader, never the host's own player; the kicked player is told, the seat freed at once, and the token and the address refused for the rest of the session |
| Pings | Every `roster_us` the host sends each seat's round trip as it measures it |

A client whose host times out tries again every `retry_us` with its token until `reconnect_us`
has passed, then reports the session `lost`.

**Discovery** (`discovery.hpp`): a client broadcasts a probe (the protocol, a nonce) to the
game's discovery port; each host listening answers with an advert (its session's port, seated,
maximum, phase, the session's id at the rendezvous, a locked flag, name). Over UDP the probe goes
to a broadcast address; on the simulated network to `sim_broadcast(port)`, which reaches every
socket bound on that port on the sender's own LAN (a router does not forward a broadcast).
A send to the limited broadcast (255.255.255.255) goes out as each up interface's own broadcast
(`udp_send`, read off `getifaddrs`): macOS refuses the limited one on a socket bound to no
interface, and other systems send it out of one interface alone. Only a machine with no such
interface (or Windows, which sends it out of every one) sends the limited broadcast itself.

## Reaching a host (M17e1)

Most players sit behind a home router's NAT, which lets a datagram in only on a mapping one of
its own made going out. Three pieces get a client to a host anyway:

| Piece | What it does |
| --- | --- |
| STUN (`stun.hpp`) | A 20-byte Binding request; the answer's XOR-MAPPED-ADDRESS is where the server saw it come from: the node's public face. The rendezvous answers it on its own port, and so does any public STUN server |
| The rendezvous (`rendezvous.hpp`) | A small public server. A host registers its session every `register_us` (the server learns its public address and says so); a client joins by the session's id, and the server sends each the other's public address with the client's nonce and a relay port with its key. Every ask is padded to the biggest answer, so the server never amplifies a flood |
| Reach (`reach.hpp`) | The two ends, on the node's own socket (its `keep_foreign` hands them the rendezvous's datagrams). The host punches: datagrams carrying the nonce to the client's public address, which open its own NAT to it, and it binds the relay. The client connects its node to the host's public address; a punch with its nonce from another port (a symmetric NAT's port for this pair) moves the connect there (`node_retarget`). After `direct_us` without an accept it binds the relay and connects through it |

Which path a pair takes follows from RFC 4787's behaviours, and the simulated NATs
(`sim_add_nat`) have them all: a full cone lets anyone in on a mapping; a restricted NAT only a
node the inside has sent to; a port-restricted NAT only that node's port; a symmetric NAT makes
a mapping per destination and lets only that destination answer. A hole opens unless one side is
symmetric and the other port-restricted or symmetric: the symmetric side's port for the pair is
one the other side never sent to. Those pairs go through the relay, which forwards between the
two addresses that bound it with the key and nothing else. A port forward
(`sim_nat_forward`) is what a router opens when it is asked (below).

The `net-reach` lab runs all 25 pairs of the five kinds (none and the four) under each preset:
direct pairs connect in a few round trips, relayed ones a little over `direct_us`.

## Opening a port (M17e2)

A host whose router forwards it a port is reached straight, whatever either side's NAT: no punch
and no relay. `portmap.hpp` asks the router for one on a socket of its own, trying three
protocols in turn (`portmap_wire.hpp` holds their messages):

| Protocol | How | |
| --- | --- | --- |
| PCP (RFC 6887) | A 60-byte MAP request to the gateway's port 5351, with a nonce and the client's own address | A NAT-PMP-only router answers it with version 0 and UNSUPP_VERSION, which moves the client on at once |
| NAT-PMP (RFC 6886) | The external address and a UDP map, to the same port | |
| UPnP IGD | SSDP's M-SEARCH to 239.255.255.250:1900; the router's description over HTTP; SOAP `AddPortMapping` and `GetExternalIPAddress` on its WANIPConnection service | A router that gives only permanent leases (error 725) is asked again with a lease of 0 |

An unanswered ask is sent again after 250 ms, then doubling, four times, before the next protocol
is tried. A mapping is renewed at half its lease, and a renewal keeps asking until the lease runs
out (a burst of loss over a few sparse asks would otherwise cost a lease with half its life
left). `portmap_close` takes it down with a lease of 0 (UPnP: `DeletePortMapping`). The host then
tells the rendezvous (`reach_host_forward`): its register names the port, and clients are
introduced by it. A router's forward is a static mapping: everything the forwarded socket sends
leaves from that port, so the host's answers come from the address the client connected to.

Over a real UDP socket UPnP's HTTP runs on a TCP stream (`tcp_send_bytes`); on the simulated
network it is one datagram each way, asked again on a timeout as TCP would resend. The real
gateway's address and the machine's own LAN address are the caller's (`PortmapConfig::gateway`,
`local`). `SimRouter` (`sim_router.hpp`) is the router on the simulated network: it answers any
mix of the three on its NAT's LAN face (`NatConfig::gateway`), cuts a lease to its
`max_lifetime_s`, gives a taken port elsewhere (PCP, NAT-PMP) or refuses it (UPnP's 718), and
only answers its own LAN. The tests also run NAT-PMP over real loopback UDP and UPnP over real
loopback UDP and TCP. The `net-reach` lab's second table runs, under each preset, a host behind
a symmetric NAT whose router speaks one protocol, and a client behind another symmetric NAT: it
maps, renews a 20 s lease for a minute, lets the client straight in and closes.

## Hosting and the server browser (M17r)

A game's HOST button and its FIND A GAME page sit on three pieces, the same for a listen server in
the player's own process and for a dedicated server:

| Piece | What it does |
| --- | --- |
| Hosting (`hosting.hpp`) | Given the game's node and session host: answers LAN probes on the discovery socket and pings on the node's own socket, asks the home router for a forward (`portmap.hpp`) and closes it at the end, registers with the rendezvous (`reach.hpp`), and, for a listed game, ADVERTISES its advert to the rendezvous every `advertise_us` and the moment its seats or phase change. `hosting_stop` unlists it at once |
| The list (`rendezvous.hpp`) | The rendezvous keeps each session's last advertise and answers a LIST ask a page at a time (seven games a page, an ask padded to the biggest page, so no answer outweighs its ask). An advertise is taken only from the address the session registered from |
| The directory (`directory.hpp`) | The browser's model: one refresh probes the LAN and reads the list's pages, merges a game found both ways into one entry by its session id, pings each entry three times (the discovery probe sent to its session address) and keeps the lowest round trip; the view filters (full, empty, playing, locked, a ping bound, part of the name, where it was found) and sorts (ping, players, name), ties by name then id |

The server around them (the process, its layered `server.cfg`, the lobby's phases, launching a
dedicated server from the game) is `engine/server`: [`servers.md`](servers.md) (M53).

A game's VISIBILITY is `lan` (the LAN only: no rendezvous, no router), `invite` (registered, so
joined by the id the host hands out, never listed) or `listed` (public). Joining an entry
(`directory_route`) is straight to its LAN address, or through the rendezvous by its id, which
punches or relays across the NATs; `session_client_attach` then seats the player over the peer
reach connected. A host behind a NAT that lets no stranger in, with no forward, is listed but
cannot be pinged: its ping shows as unknown and the relay gets players in.

The `net-host` lab runs an evening of it (`hosting_trial.hpp`) under each preset and home
router: a listen server on a home LAN, ten public arenas (one locked, one playing), an invite-only
game, a listed host behind a symmetric NAT and a LAN-only game on a LAN of its own; a friend's
browser on the home LAN and a stranger's on the internet refresh three times, join by the LAN, the
list, an invite and the relay, chat, see the game start and see it leave the list. It draws both
browsers as a game's menu would.

### A game's own servers: the server list (M18q)

A game whose servers speak a protocol of their own (Shooter's Edge's classic servers, and every
server of that protocol already running on the internet) lists them with `server_list.hpp`
instead of the directory. The game hands it four functions (`ServerQuery`): the STATUS QUERY's
bytes, its reply read into a `ServerInfo` (name, map, mode, game, the match's state, players and
slots, spectators, skill, a password, the roster and every key), and, when the game has masters, a
MASTER's query and its reply read into addresses. One refresh broadcasts the status query to the
LAN's ports, asks each master (again until it answers, `master_tries`), adds the servers the
player named, and queries every server it heard of: straight, `tries` times at most, paced one
every `gap_us` round the list so a master's thousand servers do not burst. A reply is matched to
its server by the address it came from; its round trip is the server's ping. The view filters
(full, empty, silent, a ping bound, the mode, part of the name, map or mode) and sorts (ping,
players, name, map, mode), ties by name then address.

A game whose status answer leaves out words its list needs gives a SECOND QUESTION as well
(`ServerQuery::more` and `read_more`; none by default). A server is asked it once its status answer
is in, in what the pace leaves over, so it holds no row back. Its pairs join `ServerInfo::keys`
after the first answer's own; a key both carry keeps the first answer's value, and the ping stays
the first answer's. A live update asks both again. A refresh is over when each server has answered
the second question or has been given up. The third generation's kit has its own, the short info request,
for a game that asks for it (`ListedGame::asks_info`, `kits/gen3/server_list.hpp`).

`resolve_ipv4` (`udp_socket.hpp`) turns a
master's or a server's host name into an address when the player opens the page.

Shooter's Edge's reader is `games/shooters_edge/games/q1/net/qw_browse.hpp`; its page is
MULTIPLAYER ▸ JOIN A GAME, the engine's (below) over the whole window in each game's letters
(`menu/servers_page.hpp`, `menu/servers_letters.hpp`); the `se-browser` lab runs seven of the game's
dedicated servers, a master and a silent address on the simulated network and walks the page.

## Masters every program shares

A master is written once and every program of the game has it: the server browser, the player's CLI,
the servers, the hub, and the TV, forward and proxy programs (`engine/net/shared_servers.hpp`).
They all read the `servers` folder of the player's data folder when they start:

```
<data folder>/servers/masters/<name>.cfg      a master
<data folder>/servers/hubs/<name>.cfg         a hub's web address
<data folder>/servers/rendezvous/<name>.cfg   a rendezvous
<data folder>/servers/<game>.servers          the servers the browser met, favourites among them
```

One small file each, so a master is shared by handing over a file and forgotten by taking it out:

```
// The arena community's master
address master.example.org:27000
game q2           // the game it lists; "" or no line: any
type game         // game: the game's own kind of master; community: the engine's (docs/hub.md)
ask 1             // 0: switched off
announce 0        // 1: the servers you run are listed there
```

**A game ships its masters** (`net::ShippedServer`: a name, an address and the game, handed to
`BrowserGame::shipped`, `HubSpec::shipped` and the CLI's `Spec::masters`), so JOIN A GAME finds
servers on a fresh install. They are asked beside the folder's and never written into it, so an
update brings its new ones to every player and drops the dead ones. A file with a shipped one's name
or address, for the same game, stands in its place: `ask 0` switches it off (what `masters remove`
writes), another address moves it. A shipped master is only asked, never announced to, and one that
does not resolve is no trouble to the player. Every name is looked up at once
(`resolve_ipv4_all`), so the page waits for the slowest and not for each in turn.

- **Only asked, unless the file says `announce 1`.** A server started to try something never shows
  up in public by accident. Only a `community` master is announced to by the engine; a game with
  masters of its own kind reads the same line for them.
- **The word `shared`** in a program's setting of masters stands for the folder's: `sv_master`,
  `hub_master`, `hub_browse_master`, `--master`. It is their default. Words without it are the program's
  own answer and the folder is left alone; `"shared other.example.org:27900"` is both; `""` is none.
- **Moved once.** What a player wrote in `sb_masters`, `sb_hubmasters` or `sb_hubs` moves into the
  folder when JOIN A GAME next opens, and the console says so. A game's or a settings pack's default
  stays where it is. `sb_rendezvous` is read before the folder's and is not moved: a join through a
  rendezvous reads it too.
- **The CLI:** `masters`, `masters add <host:port> [--announce]`, `masters remove <name>`. A game whose
  data folder is not its preferences folder says where it is with `Spec::data_folder`.
- **Another machine:** copy the folder and point at it: the hub's `--shared-servers=<folder>`
  (`hub_shared_servers`), the CLI's `--shared-servers`. A program there with its own list needs none.
- A file that does not read is left out with a line saying which and why; a master that does not
  resolve too, so everything starts offline.

What a game gives: `shipped`, above; `BrowserGame::folder` and `id`; `Asks::shared_game` of the
CLI (one that serves several games asks each game's own masters); `ServerGame::data_folder` and `shared_game`;
`HubSpec::data_folder`, `browse_game` and `known_masters` (the masters its install names, so the hub
asks those the browser asks); a program that only takes `--master` calls `master_addresses`.

**In the classic games** (`games/shooters_edge/net/shared_masters.hpp`): each game's network row
names the masters it ships (`ServerAsks::shipped`, a table in its own `defs/`), and
`shipped_masters` joins the games built in. A program says once where its data folder is
(`set_shared_data`: the window, `sesv`, `sefwd`, `setv`; again when the player moves it); one that
says nothing, a test or a lab, reads no folder and asks no shipped master, so nothing it opens
reaches a real one. A classic server is listed at the game's masters whose file says `announce 1`
(`announce_masters`), beside those its own settings name, and only while others can join. `setv` of a
game whose TV reports in the game's own protocol (`NetModule::tv_own_masters`: Quake III Arena)
takes the `type game` files, every other one and `sefwd` the `community` ones; both take
`--shared-servers=<folder>`, and `--cfg-trace` says what is in it. `globalservers <n>` counts the
masters of `sb_masters` first, then these.

## The server browser page

`engine/serverlist/server_browser.hpp` (`ge::serverlist::ServerBrowser`, M106h1e) is JOIN A GAME for any
multiplayer game. It is built over the server list, the rendezvous's directory, web fetches and the
forwarders' route finder (above). The game passes in a `BrowserGame` with these fields:

- `query`: its status protocol, with the masters' and the rendezvous's numbers.
- `routes`: its forwarders' route query.
- `masters`: the masters its install names.
- `filters`: the game's own filters (below), at most nine with a key.
- The LAN ports and the master port.
- `folder` and `id`: the player's folder for the game and the game's name in it; the servers met are
  kept in `<folder>/servers/<id>.servers`.
- `words`: how the search reads a decorated name as plain text, and a map's title.
- `read`: a file reader.
- `has_map`, `needs`, `watch`: whether the player has a map, what else a server asks for in words, and
  the console command that watches its match (left out: the console's `observe <address>`, when the
  game has that command).
- `hub_game`: its name at a hub.
- For labs, up to four transports that stand in for the page's own sockets.

Each frame the game calls `frame` and `input`, then `draw`. A game with its own look calls
`first_row` and the readers instead, then hands its row boxes and buttons back with
`take_layout`.

- **Settings.** `attach` binds every `sb_` setting to a console and adds `connectbr` and
  `observebr`, which join by the fastest route found; `observebr` ends in the console's `observe`,
  and sets `spectator` before a `connect` only where a game has no such command. Without a console the page keeps the
  settings in its own fields.
  - People: `sb_friends`, names with a `;` between.
  - Sources: `sb_lan`, `sb_masters`, `sb_hubmasters`, `sb_hubs`, `sb_rendezvous`, `sb_servers`.
  - Filters: `sb_hidefull`, `sb_hideempty`, `sb_hidenotempty`, `sb_hidedead`, `sb_mode`,
    `sb_mod`, `sb_maxping`, `sb_hidehighping` with `sb_pinglimit`, `sb_hideonlybots`,
    `sb_hidelocked`, `sb_info_filter`; the saved searches `sb_filter1` to `sb_filter9`, and
    `sb_filters`, the numbers of those that are on.
  - Columns: `sb_columns`, names in their order; while it is empty the `sb_show*` switches say.
    `sb_status` is the panel about the server picked.
  - Sort: `sb_sortservers`.
  - Asking pace: `sb_liveupdate`; the tries, waits and asks a second are fixed.
  - Joining: `sb_autohide`.
  - Routes: `sb_findroutes`.
  - Refresh: `sb_autoupdate`.

  A game may bind its own one-column sort setting to `own()`.
- **Sources.** An open asks:
  - the masters (`sb_masters`, the shared folder's, then the install's);
  - the favourites;
  - the LAN, one broadcast per port;
  - the community masters (port 27900 by default);
  - the rendezvous's list (port 3478 by default);
  - the hubs (`sb_hubs`, web addresses), below;
  - the address book (`adr0`, `adr1`, and on).

  A master word may be a web list instead: plain text, one address a line, or `+N` or `-N`
  followed by a URL for packed records of N bytes (6 by default). `use_sources` replaces all of
  this for one open, with `favorites://`, `broadcast://`, `quake2://` and `file:///` words.
- **Rows.** The engine's filter and its view by columns give the rows.
  - Sort codes, in the order LEFT and RIGHT step through them: `3` ping, `6` players, `1` name,
    `5` map, `m` mode, `4` game, `2` address, `7` frag limit, `8` time limit, `s` skill. A `-`
    sorts every code after it from high to low. O turns that order round.
  - Filter keys: E hides empty servers (`BrowserInput::full` the full ones), M steps through the modes the servers
    name, P steps the ping bound through 50, 100, 150 and 250.
  - A game's own filters (`GameFilter`): each names a word its servers answer with, and choices
    of which value hides a server (or every value but one). A server that does not send the word
    is taken to say the filter's `unsaid`. The player's choice is the game's own setting, which
    the page reads and writes; a click on its box (`BrowserInput::filter`) and the filters'
    view step it, and the choice in force is named beside the shared filters. The filters live in a `FilterSet`
    (`engine/serverlist/game_filter.hpp`), which a page of a game's own takes as it is.
  - The hidden count is the servers that answered but the filters hide.
- **Kept between sessions** (`engine/serverlist/server_index.hpp`). Every server met, with its last
  answer whole, its ping, when it was heard, when a master last named it, how often it stayed silent
  and when it was joined. An open lays them all in before a packet goes out: `stale(index)` says one
  has not answered yet, and one that stays silent goes as `sb_hidedead` says. At most 2048; one no
  master names and that has not answered for 14 days is forgotten, unless it was joined or is a
  favourite. The file is written on a thread of its own.
- **Asked gently.** What is known is not asked for again until it has aged:

  | Asked | Again after |
  | --- | --- |
  | a master or a web list | 5 minutes; 30 seconds when the player presses R |
  | a server that answered, or was given up | 30 seconds |
  | a server silent 5 times running | an hour |

  The selected server is asked first, then those on the screen, then those with people on, then the
  rest. An open with `use_sources` asks all it names and shows them alone. The `server-browser` lab
  counts the packets of a first open, a reopen and ten minutes on the page.
- **The search** (`engine/serverlist/server_search.hpp`). `set_search` narrows the list to a player's
  words, under the filters in force: every word must be found, in part, whatever its capitals and
  accents, and a `-` leaves out.
  - Bare words look in the name, map, map's title, mode, mod, players, teams and address; `player:`,
    `map:`, `mod:`, `mode:`, `name:`, `team:`, `address:` and `country:` in one of them.
  - Figures: `ping:<40`, `players:>0`, and `bots:`, `free:`, `watchers:`, `left:` (minutes).
  - Marks: `is:playing`, and `favourite`, `recent`, `empty`, `full`, `locked`, `warmup`, `bots`.
  - Any setting the servers send, by its name: `timelimit:20`, `fraglimit:>20`. One nobody sends is
    said in `note()`.
  - `match(index)` says where the words were found and on which player, for a look to show.
- **Saved searches.** Nine, each `NAME=words` in the search's own words, any number on at once under
  the typed ones: `toggle_saved`, `save_filter`, `saved_filters`. PLAYERS (`players:>0`) and NEAR
  (`ping:<60`) come with the page.
- **Filter rows.** `filter_rows()` gives every filter as a name, a value in words and whether it hides
  anything, the standing ones and then the game's; `step_filter(row, way)` steps one. A panel
  draws them and needs to know no filter by name.
- **Who stands first.** The favourites (what `sb_servers` and the address book name; `toggle_favourite`
  writes `sb_servers`), then the servers a friend is on, then the last five joined, then the rest,
  each group by the sort. `group(index)` lets a look draw a line between them. A server's figures,
  filters and sorts count people, never bots.
- **A place waited for.** `wait_for(index)` asks that one server every 5 seconds, every 10 after five
  minutes, for half an hour at most, as long as the game calls `frame`, the page open or not.
  `take_opened()` gives the address once a player's place is free; `waiting()` says how it stands.
- **Quick join** (`browser_quick.cpp`): J, or the console's `quickjoin`, joins the best server the
  search and the filters leave.
  - It must have answered since the list was last asked for, have a place for a player, and want
    nothing he lacks (a password, a map, what the game's `needs` names).
  - One with people on comes before an empty one, then the best ping, by the route when one is
    found. A favourite or a friend's server counts as 20 ms nearer.
  - A list never asked for, or not for two minutes, is asked for first: it joins once the answers
    are in, or after 4 seconds with the best so far. A game calls `frame` while `quick_joining()`,
    and hands `offer` the game to look for when the page was never opened.
  - `note()` and the console say what it chose, or how many servers were full, locked or on a map
    he lacks when none fits.
- **What is known before a join.** `record(index)` is the answer as the engine's status record (phase,
  time left, teams, players with their pings), the one the hub shows; `facts(index)` says whether the
  server is locked, runs a map the player lacks, needs something else, and can be watched.
- **Hubs** (`browser_hubs.cpp`, `hub_servers.hpp`). Each hub in `sb_hubs` is asked
  `/v1/servers?has_players=1` once a minute while the page is open, and the answer is read on a
  thread. What it says of a server shows at once, `stale`, as heard when the server told the hub;
  it never replaces a fresher answer of the server's own, and the server is still asked, for only
  this machine can measure its ping. The relays and streams a hub names stay with the server
  (`watch` gets them, `record` holds them). `BrowserGame::hub_game` leaves out other games' servers.
  `still_url(index)` is the hub's picture of the map, for a player who lacks it.
- **Four views** (`view()`, `browser_input.cpp`), the keys as DEMOS has them:
  - `list`. F, `/`, or UP from the first row (where the look draws a search line: a `Press::find`
    box) goes to the search line. There the text typed is the words, narrowing at once; ENTER or
    DOWN goes back to the list, DELETE empties it, and ESC empties it before it leaves the page.
  - `preview`, on SPACE, and SPACE back: the picked server's match. UP and DOWN go on to the next
    server, LEFT and RIGHT along its players (`preview_order`, `preview_player`); with
    `BrowserGame::players_by_rows` UP and DOWN take the players and LEFT and RIGHT the servers. N
    makes the player picked a friend.
  - `filters`, on V or TAB: `filter_rows()` with `filter_selected()`, LEFT and RIGHT to change.
  - `columns`, on C: every column; UP and DOWN choose, LEFT and RIGHT move, ENTER hides or shows,
    each change kept in `sb_columns` at once. The last one shown stays.

  A game gives the page the text typed (`BrowserInput::typed`) and the named keys; off the search
  line the page reads its letters itself: T spectates, Q waits, L keeps a favourite, K keeps the typed
  words under a free number (or frees the number that has them), R refreshes, O turns the sort, E, M
  and P filter, J joins the best server, X turns the routes on and off, C opens the columns,
  1 to 9 turn the saved searches on and off. `BrowserGame::keys` names a game's own key for any of
  them; `keys()` and `key_words()` tell the ones in force.
- When a refresh is over, the player's alias `f_sbrefreshdone` runs.
- **Joins.** ENTER, or a click on a row, runs `connect` on the selected server.
  - A match the rendezvous lists and that never answered sits behind a home router. The page
    sets `cl_reach` to reach it.
  - `route_words(index)` says what a hop gives a server, "28 through NAME, 52 straight", and nothing
    where the straight way is as good.
  - With `sb_findroutes`, the join goes through the forwarders on the fastest route and sets
    `cl_proxyaddr` to their chain.
- **The look.** `browser_draw.cpp` draws the page on the engine's list page (`docs/console.md` § The
  list page) in the letters a game lends (`draw(out, letters, dress)`), or in the engine's own.
  - A thin line parts the favourites, a friend's servers, the last joined and the rest. A server
    known only from an earlier answer is faded. PLAYERS counts people; BOTS has a column of its own
    while any server has some.
  - The saved searches, each with its key, and the game's own filters are buttons beside the search
    line, lit while they hide servers. How many are hidden, and by what, stands over it.
  - `preview` fills the window with the map's picture (`BrowserGame::map_picture`), the game's
    scoreboard (`BrowserGame::board`) or the players between its two bands, and says when all of it
    is as the server was last seen and whether it is silent now.

  `problems()` names words outside the window or over others.

## Replication (M17f)

The server-authoritative model, for fast action, racing and the persistent world alike:
`replicate.hpp` over a node, two unreliable channels (snapshots down, inputs up), and a game
that names its entities' fields and its step.

| Piece | What it does | Why |
| --- | --- | --- |
| The schema | Up to 16 fields an entity, each quantized to its bits over [min, max]; an angle wraps | A snapshot carries bits, not doubles: a position to half a millimetre over 512 m is 20 bits |
| Quantized state | The server keeps every entity's state on the grid after each tick and each `replicate_set` | A client that replays the same inputs from a snapshot through the same step reaches the server's own doubles: on a link that loses nothing a prediction is never corrected (the tests hold it to zero) |
| Deltas | Each client's snapshot is written against the newest one it acked, still in the server's ring: each row's changed fields under a mask, a new row whole, a gone row by its id; whole when no acked one is left | A world standing still costs a header (a head byte holding the kind and the flags, then varints: about 7 bytes); a moving one only what moved |
| Interest | A client is sent its own entity and those within `interest_radius` on two named fields, and as `visible` allows; a row out of sight is sent gone | The persistent world's and the open world's "what is near you", and nothing hidden is sent (M17l) |
| The budget | `snapshot_budget` caps a snapshot's bytes; rows are written stalest first, a row's priority being how many ticks the client's copy (the baseline's) is behind; a row left out keeps the baseline's value | Deltas against acks that lag form chains of baselines: a priority reset when a row is sent would starve it in the other chain for ever, so the age is read off the baseline itself |
| Inputs | Each tick's input goes up with the last `redundancy` (4) beside it, less those the server has said it heard (every snapshot names the newest input it heard); the oldest sent is a change against that heard one, each after it a change against the one before; the server queues them by number and applies one a tick | One lost packet costs nothing. A tick with none waiting steps the last again and the queue grows by one, a buffer the link's jitter set; inputs lost past the redundancy are taken to be the one before them, less those the repeats stood in for, so the entity is stepped as often as the client stepped it |
| Prediction | The client steps its own entity at once, and on each snapshot replays every input the server had not applied over the server's state; a difference is kept as an error drawn out through a critically damped spring (half-life `spring_halflife_s`, 1/15 s) that carries its own velocity, or shown at once past `snap_distance` (a teleport, a respawn); `spring` off, the error decays by `smoothing` a tick | A decay jumps the drawn velocity at every correction, a kink the eye catches; the spring starts from the velocity the path already had, so it bends instead |
| Time sync (M17n) | Each snapshot carries the client's SLACK: the fewest of its inputs left waiting on the server over the last half second (-1: a tick went without). The client runs its tick `replicate_client_dilation` times as fast (within 3%) to hold the slack at zero, one in reserve for a few seconds after a window ran short | A clock a little fast piles inputs up on the server (a third of a second of lag within a minute at 2%); a little slow starves it (a repeated step, a correction). Held at zero, an input arrives just in time whatever the drift |
| Interpolation | With time sync, others are drawn behind the client's reckoning of the server's tick by what the last 64 snapshots' arrivals needed (how far the reckoning had run past the newest snapshot when the next came), eased up quickly and down slowly; with sync off, `interp_ticks` (6) behind the newest heard of. Between snapshots, a cubic Hermite curve whose slopes come from the snapshots either side (`cubic`); past the newest, carried on at the last velocity for up to `extrapolate_s` (0.2 s, then held; a field with `extrapolate` false is held at once) and blended back over `extrapolate_blend_s` once the late one arrives | On a clean link the others are drawn 38 ms behind instead of 100; on a jittery one the delay grows until they rarely stand still. Straight lines turn a corner at every snapshot, and a held entity stops and starts |
| The tick rate | `tick_hz` is the game's (`sv_fps`): every duration above is set in seconds and turned into ticks at it | A shooter at 72 Hz and a racer at 120 behave alike with the same settings; the `net-predict` lab runs both |
| Lag compensation | Each input names the tick the client was drawing; `replicate_rewind` returns any entity at that tick (fractional) from the server's quantized history | A hit is judged against what the player saw |

Nothing reads a clock or draws randomness: the exchange over the simulated network replays to
the bit, and the `net-replicate` lab's hash says so. In that lab 32 clients and 64 movers the
game moves cost about 190 kbit/s a client with no budget; `--budget=600` holds every client
near 140 kbit/s on every preset, the stalest rows going first. With no loss nothing is
corrected; over the `bad` preset (90 ms, 5% loss in bursts) a prediction is corrected about once
a second, by a few metres at worst after a long burst; the server's rewinds land on what the
client drew (a median gap of zero).

## Prediction, state of the art (M17n–M17q)

M17f predicts the client's own entity, replays the inputs the server has not applied over each
snapshot, decays a correction's error, interpolates the others a fixed six ticks back and rewinds
for hits. Four rows take it the rest of the way, each measured by the `net-predict` lab under every
preset (the prediction's error against the server, how often and how far it corrects, the drawn
path's jerk, the view delay):

| Row | What | Why |
| --- | --- | --- |
| M17n (built) | Time sync: the client's tick locked to the server's; the client ahead by just enough that its input lands a target buffer early; the server reports each client's input queue and the client dilates its tick a few percent to hold it; the interpolation delay set by the jitter measured | A fixed lead stalls on a bad link and wastes delay on a good one; dilation keeps the queue at its target with no stall, no repeat and no drop, and the view as fresh as the jitter allows |
| M17o (built) | Corrections drawn through a critically damped spring, velocity continuous, snapping only past a distance; others on cubic curves through their velocities; a capped extrapolation by the game's own step when snapshots are late | A decay alone leaves a kink in the velocity the eye catches; a late snapshot should not freeze the others |
| M17p (built) | The predicted world: what the client's input touches resimulated with it, others' inputs taken as their last; events predicted under a client's id, matched or undone; a resimulation budget | A player who bumps another or fires sees it at once, not a round trip later |
| M17q (built) | Sub-tick inputs applied at their fraction of a tick; the rewind capped (the shooter favoured up to a limit) and the hit confirmed; a finish line's order at sub-tick resolution | A tick is 16 ms: a press, a shot or a finish should not be rounded to it |

M17n is built; the `net-predict` lab measures it. With 16 clients whose clocks run 2% fast or
slow, an input's p95 from the hand to the server's step falls from 367 ms to 50 on `lan` and from
467 to 250 on `bad`, and the corrections a minute fall by up to seven times. With true clocks the
view delay falls from 100 ms to 38 on `lan`, 106 to 61 on `broadband` and 120 to 88 on `wifi`,
drawing past the newest snapshot under 1% of the time. On `awful` it grows from 317 ms to 444 and
stands still 3% of the time instead of 8%: there the delay buys smoothness, and M17o's
extrapolation will take some of it back.

M17o is built on top, measured by the same lab at 72 Hz and 120 Hz in three modes (fixed, time
sync, smooth). Against time sync alone, at 72 Hz the others' drawn jerk at the 99th percentile
falls from 12,900 m/s³ to 4,600 on `broadband`, 25,300 to 7,600 on `wifi` and 83,400 to 59,700 on
`awful`. The own entity's jerk, less the ticks where its own input changed, falls from 26,200 to
6,100 on `bad` and from 37,900 to 7,600 on `awful` (at 120 Hz, 43,900 to 3,900 and 85,600 to
9,200). Drawn past the newest snapshot, the others land a mean 0.28 m from the server's truth when
held and 0.01 m when carried on (`bad`, 72 Hz). At 72 Hz on `lan` an input reaches the server's
step in 14 ms and the others are drawn 31 ms behind; at 120 Hz, 8 ms and 19.

M17p is built on top: the other players within `predict_radius` of the own entity (at most
`max_predicted`, kept out to 1.5 radii) are stepped beside it by their last inputs, which the
server sends in a trailer on the snapshot (kind 3: each nearby player's id and newest input), and
a game's `Schema::interact` resolves each contact on both ends with the same step. A contact
beginning is an event (`kContactEvent`, the other's id): the client predicts it under the input
that caused it, the server sends its own over the reliable `event_channel`, and each one ends
`confirmed` (matched within `event_slop_s`), `undone` (never came within `event_wait_s`),
`unpredicted` (the server's, about an entity the client was predicting) or `heard` (about one it
was not). A replay costs an entity-step per input per predicted entity; past `resim_budget` the
farthest leave it. Past `predict_max_s` (0.1 s) of replay a stale input guesses worse than the
curve draws, so the others fade back to the curve through the spring and come back at three
quarters of it. The lab's joust (16 clients in pairs, each charging its partner for a second and
backing off the next, at 72 Hz) measures it: corrections a minute fall from 7.9 to 0 on `lan`
(every contact confirmed), 13.1 to 5.8 on `broadband` (96%) and 92 to 14 on `wifi`; on `mobile`,
`bad` and `awful` the replay is past the horizon and the partner is drawn as interpolated (their
rows differ from the interpolated ones only by the network's draws, which the trailer's bytes
move: other seeds swap which is lower).

M17q is built on top. Each input carries the moment it was drawn: `replicate_client_input`
takes when within the frame the player pressed (`press`, 0 to 256 of the frame), the client
records the render tick at that moment, and the input message carries it per input (a u16, how
far behind the message's view). The server keeps it with the queued input and, for the input it
applies, `replicate_server_rewind_for` rewinds any entity to it. The rewind is capped
(`rewind_max_s`, `sv_rewindmax`, 0.35 s): the shooter is favoured up to the cap, and a shot drawn
further back is refused, so a lagging player cannot shoot into the past. A hit is an event
(`kHitEvent`, the target's id): the client shows it at once, and the server confirms it or the
client undoes it. A press's moment inside the tick is the game's to carry in its own input
bytes when its step needs it (a jump begun mid-tick), and a finish inside a step is ordered by
`racing::crossing_share` (the share of the step at which the line was crossed) instead of tied.
The lab's shots (16 clients firing four times a second at a crowd that turns every half second,
at 72 Hz) land within 1 cm of where they were drawn at the 95th percentile on every link up to
`mobile`, all of them confirmed but for 2 to 4 of 1,250. Judged by the one view an input message
carried before (the newest input's), they land 17 cm off on `broadband`, 31 on `wifi` and 35 on
`mobile`. On `bad` the cap refuses 84% and on `awful` all; with no cap `awful`'s land.

Which of them a kind of game uses: a shooter all four; a racer its own vehicle predicted (M17n,
M17o), rivals extrapolated a little so they are drawn where they are, contacts on the server
(M17p); a fighting game rollback (M17g) with M17n's sync; a strategy game lockstep; a persistent
world M17n and M17o for its own movement only. Character movement (M28d) reconciles an
`kits/move` body on top of them: the body as a row and the command as bytes
(`kits/move/wire.hpp`), the `move-predict` lab (`docs/movement.md` § Prediction).

## Rates and live tools (M17f2)

A client asks for its own rates and the server caps them, as the settings a player tunes in a cfg
(the console's names in brackets). `add_net_cvars` (`engine/net/net_cvars.hpp`) binds every one of
them to the `ReplicateConfig` a game makes, the game's own values as the defaults, so a shooter
can start at 72 Hz and a racer at 120; `net_cvars_apply` turns `cl_interp`'s seconds into ticks at
`sv_fps`:

| Setting | Side | What it does |
| --- | --- | --- |
| `ReplicateConfig::rate` (`rate`) | client | snapshot bytes a second it takes; each snapshot gets rate / its snapshots a second, at least 64 bytes, the stalest rows first |
| `update_rate` (`cl_updaterate`) | client | snapshots a second it asks for; sent every max(`send_every`, tick_hz / update_rate) ticks |
| `cmd_rate` (`cl_cmdrate`) | client | input messages a second; each carries every input since the last and `redundancy` before them |
| `redundancy` (`cl_cmdbackup`) | client | the most inputs repeated in a message (none the server has said it heard) |
| `interp_ticks` (`cl_interp`, s) | client | how far behind the newest snapshot others are drawn without time sync |
| `sync` (`cl_timesync`) | client | time sync (M17n) on or off |
| `spring`, `cubic` (`cl_smooth`) | client | smoothing (M17o) on or off |
| `extrapolate_s` (`cl_extrapolate`) | client | the most the others are carried past the newest snapshot |
| `rewind_max_s` (`sv_rewindmax`, s) | server | the furthest back a hit is judged (M17q); a shot drawn earlier is refused |
| `predict_radius` (`cl_predictworld`, m), `predict_max_s` (`cl_predictmax`, s) | client | the predicted world (M17p): the other players this near predicted beside the own entity, while the replay is no longer than the horizon |
| `max_rate` (`sv_maxrate`), `max_update_rate` (`sv_maxupdaterate`) | server | the most any client is sent, whatever it asks |
| `tick_hz` (`sv_fps`, latched) | both | the step's rate, 10 to 240 Hz, which turns the rates and durations into ticks; a change waits for a new map or a restart |

The client's ask rides on every input message (`rate` u32 and `update_rate` u16), so a change
takes effect on the next one. Finding the right numbers is an experiment, and three tools run it:

- **`ge net sweep`** runs a replicated world (`replicate_trial.hpp`: clients steering movers, a
  crowd the server moves, prediction, interpolation and rewinds, the same world the
  `net-replicate` lab measures) once a value of one knob: a rate, `interp`, `backup`, the tick, or
  any link condition. It tables the bytes each way on the wire, the view delay, the corrections,
  the snapshots lost and the rewind gaps, and names the cheapest value within reach of the best
  corrections and delay, a preset at a time.
- **Drop patterns** (`LinkConditions::drop_every`, `drop_run`; `--link=drop-every=2` on `ge net
  sim` and `ge net sweep`) lose the same packets of every period, drawing nothing: "every other
  packet" as an experiment rather than a weather.
- **Fake conditions on a live transport** (`transport_fake`, `FakeLink`) put a real game's sends
  through the same fates (delay, jitter, loss, a pattern), held in a fixed pool and sent on the
  transport's next send or receive: a LAN game plays as a bad link would (`net_fakelag`,
  `net_fakeloss`, `net_fakejitter`, behind `sv_cheats`).
- **The live tap** (`tap.hpp`) mirrors every datagram a running node sends and receives, as one
  pcap record behind a mark, to a loopback port; **`ge net watch`** listens there and prints each
  connection's packets, kbps, round trip and loss every second, then saves what it saw and
  measures it as `ge net stats` does. Nothing in the game stops or changes: the tap costs a
  loopback send a datagram.

## Configs over the session (M21c)

A server's settings are its clients' too, and a client's own are the server's to read, so the
session carries both (`engine/net/session.hpp` § CONFIGS, tied to a console by
`engine/net/session_config.hpp`):

- **The server info.** Each frame the host compares the info string of its `kServerInfo` cvars
  with the last it sent (`session_host_follow_cvars`) and sends it on the session's reliable
  channel when it moved; each player gets it in the welcome too. The client applies it from
  `Source::server` (`session_client_follow_cvars`): the server's cvars take its values and a
  client's own `set` of one is still refused; names the client does not know are created; and
  `sv_cheats` among them decides whether the client's cheats may move. A change reaches every
  client within its round trip: the `net-config` lab measures it at half a round trip on every
  preset (10 ms on `lan`, 130 on `bad`), against the slowest client's smoothed round trip.
- **The user info.** The client sends the info string of its `kUserInfo` cvars (`rate`,
  `cl_updaterate`, the name) when it moved; the host keeps each seat's (`SessionHost::user_info`)
  and reads a key with `session_user_value`.
- **Stuffed text.** `session_host_stuff` sends console text to one player or to all; the client's
  console runs it from `Source::server`, so only commands registered `kStuffable` run and only the
  server's cvars are set (`docs/console.md` § Tiers). A stuffed `quit` and a stuffed `rate 1` are
  refused and counted (`ClientConfig::refused`), the console's problem naming each.
- **The fake link.** `net_fakeloss` (%), `net_fakelag` (ms) and `net_fakejitter` (ms) are cheats
  (`add_fake_link_cvars`): refused while the server's `sv_cheats` is 0, put on this end's sends by
  `fake_link_follow` (the transport's `FakeLink`) when it is 1, and back to 0 (and off the
  transport) the moment the server turns cheats off. In `net-config` 30% fake loss lifts the
  host's measure of one client's stream from the preset's own (0 to 3%) to 30 to 33%, and it falls
  back at once.

## Lockstep and rollback (M17g)

The model where only inputs cross the wire, for a strategy game (thousands of units, a few bytes
of orders a second) and, with rollback, a fighting game or a two-player racer: `lockstep.hpp`
over a node in a mesh (every seat connected to every other), one unreliable channel, and a game
that gives its step, its digest and, for rollback, a save and a load of its state.

| Piece | What it does | Why |
| --- | --- | --- |
| Seats and turns | Each player is a seat; a seat's input for a turn is whatever bytes the game gives it (orders appended with `lockstep_input`, or a pad's state set with `lockstep_set_input`), up to 128 | The engine names no unit or order: a turn's input is opaque bytes every peer hands the same step |
| Input delay | The pending input is closed as the seat's input for turn T + `delay` when the peer starts turn T; the turns below the delay are empty for every seat | An order has `delay` turns to reach every peer before it is due, so on a good link nobody waits; a session starts without waiting |
| Lockstep | A turn is `turn_steps` steps; a peer starts a turn only with every seat's input for it, or STALLS (`lockstep_waiting` names the seats) | Nothing is predicted and nothing undone: the strategy game's model, whatever its world's size |
| Rollback | A step a turn; a missing input is predicted as the seat's newest; when the real one arrives and differs, the state is loaded from before that step and every step since run again; a peer more than `max_rollback` steps past the last step every input is in for stalls | The local player's input is felt after the delay alone (a step on every preset but the worst); the game keeps `max_rollback` + 1 states |
| The message | Every send carries each of this seat's inputs some seat has not acked, how many turns of every seat's inputs this peer holds (the acks), and this seat's final step digests not yet acked; one message to every peer each `send_every` updates | One lost packet costs nothing; acks trim what is resent |
| Digests | After every step whose inputs are all real, the game's digest is kept and sent; every peer compares each seat's with its own, step by step | A desync is named by the step it happened on (`lockstep_desync`), a round trip after it was stepped: the cheat check M17l builds on |

Nothing reads a clock or draws randomness: the `net-lockstep` lab's hash says so. In that lab
four strategy seats in turns of 6 steps (100 ms) with 2 turns of delay never wait on `lan`
through `mobile` (an order is felt 233 ms after it is given at the median: the delay plus the
rest of the turn it was given in), wait 2% of the time on `bad` and 36% on `awful`; two fighting
seats with a step of delay feel their own pad a step later on every preset but `awful`, rolling
back about 13 times a second, by 1 step on `broadband`, 3 on `mobile` and 6 on `bad`. A desync
planted on one step of one seat is named on that very step on every preset, seen 17 ms after it
was stepped on a LAN and 233 ms on `awful`. Sending a message every update costs about 90
kbit/s a peer on a LAN, mostly headers; every third update cuts the inputs' bytes by a third and raises
`bad`'s waits from 2% to 7% (`--send-every`).

## Voice (M17h)

Players talk over the session: `voice.hpp` on an UNRELIABLE channel of the session's node, the
codec in `voice_codec.hpp`, the microphone in `engine/platform/audio.hpp` (`open_audio_in`), the
cvars in `net_cvars.hpp` (`add_voice_cvars`; the host's in `add_voice_server_cvars`) and every voice played on a stream of the synth.

| Piece | What it does | Why |
| --- | --- | --- |
| The codec | Opus in its voice mode, mono at 48 kHz, 20 ms frames at a CONSTANT bitrate (24 kbit/s: 60 bytes a frame), in-band FEC sized for 10% loss, the decoder's concealment; libopus is the one the video export already pins (`cmake/Codecs.cmake`), and a build without it runs a stand-in of the same frame size that plays silence | The standard for speech; a constant size makes a link's packets a function of the session alone, so the lab's digest holds on every platform even though Opus's samples are floating point |
| The gate | Push to talk, voice activity (a level that opens it, a lower one under which a hangover of 300 ms runs down), or open; a spurt's first frame is flagged `start` and the frame the gate closes on `end` | Nothing is sent while a player is silent; the end flag lets a listener stop at once instead of concealing past the word |
| The frame's two numbers | A SEQUENCE (frames sent, their order) and a CLOCK (frames cut, sent or not, the time they were spoken) | Across a pause the sequence steps by one and the clock by the pause: the jitter buffer times arrivals by the clock, so a pause is not mistaken for jitter |
| The relay | The host stamps the talker's seat from the peer, checks the route by the session's rules (everyone, the team, one player, the near ones by `SessionConfig::hears`), holds each talker to a bucket of 10 frames and one more each 20 ms (`sv_voiceflood`), honours a server mute, and sends each listener its copy | A client never names itself and is never sent a voice it may not hear; the same rules and the same earshot as chat |
| The jitter buffer | Frames into 32 slots by sequence; a spurt starts playing once the buffer holds its target or the first frame has waited that long; each 20 ms the frame is decoded, or rebuilt from the next frame's FEC copy, or concealed (at most 3 in a row before the spurt is taken as over); a late frame is dropped; the target, 1 to 12 frames, is chosen at each spurt's start from the p95 spread of the last second's transit times, one frame more after a late one; a buffer past its target by 4 frames drops its oldest | Delay changes between words, never inside one; one lost frame costs nothing audible, a burst a short fade |
| The mix | Each talker a synth stream (`Synth::stream`, `feed`, `queued`, `steer`) kept two frames ahead, at the player's volume for that talker (0 mutes) times the game's placing (`voice_distance_gain`: full within `near`, falling as near/distance, faded to nothing at `far`, and a pan) times `voice_volume` | Voices go through the same limiter as every other sound; the stream's ring is lock-free between the game thread and the audio thread |

The `voice` lab seats four talkers on a dedicated host, one on each route, and has every client
hear the others; 20 s on each preset at 24 kbit/s (run 2026-10-29):

| preset | routes | played | rebuilt | concealed | delay p50 | mouth-to-ear p50 / p95 | up kbit/s | SNR against the clean decode |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| lan | ok | 100% | 0% | 0% | 20 ms | 80 / 120 ms | 37 | 35 dB (the same samples) |
| wifi | ok | 97.9% | 0.9% | 1.2% | 40 ms | 150 / 170 ms | 33 | 33.5 dB |
| bad | ok | 91.1% | 3.2% | 5.7% | 80 ms | 350 / 380 ms | 31 | 29.7 dB |
| awful | ok | 79.4% | 6.4% | 14.2% | 140 ms | 650 / 700 ms | 30 | 23.2 dB |

FEC off, `bad` conceals 8.9% instead of 5.7% and `awful` 20.6% instead of 14.2%. A voice crosses
two links (talker to host, host to listener), so it meets a preset's loss twice; the presets' loss
comes in bursts, which FEC (one frame back) mends only at their edges. Mouth to ear is the frame
(20 ms), the synth's two queued frames, the playout delay and both links' latency.

### The microphone, echo and hearing yourself (M191)

`platform::Microphone` (`engine/platform/microphone.hpp`) is a game's one microphone: chosen by
`voice_device` (the system's default when empty, or while the chosen one is unplugged), open only
while voice chat (`talk`) or the test wants it, and read cleaned by `read`. `ui::MicRows`
(`engine/ui/mic_rows.hpp`) puts Mic Device, Mic Test and the line that says what is wrong on a game's
audio page, with the live meter on the test and on Mic Sensitivity.

| Piece | What it does | Why |
| --- | --- | --- |
| The echo canceller (`engine/audio/echo.hpp`, `voice_echo`, on) | Learns the way from the speakers to the microphone (up to 320 ms, a Kalman filter in the frequency domain) from what the device played, and takes it out; what it may have missed is turned down by up to 30 dB. It acts only while what it expects really comes: with headphones the microphone passes as it is | A player on loudspeakers sends the others their own voices and the game's sound; and hearing yourself beside a speaker is a loop |
| The test (`engine/net/mic_test.hpp`, `voice_test`) | The microphone through the gate, the codec and the decoder to the player's own speakers; nobody else hears it, and it needs no game joined. Beside speakers it plays 6 dB down, its pitch moved by 5 Hz so that the canceller can tell a voice from its echo | It is what the others hear, after everything that changes it |
| The howl guard (`engine/audio/howl.hpp`, the test only) | A single pitch that stands out for 0.2 s is cut and listened for: if it dies with the sound it was feedback, and the test comes back 12 dB down, the second time it stops, with a line that says to use headphones. If it goes on it was the player whistling | Whatever the canceller misses (the speakers turned up in the middle of a word) is over before it hurts |

It costs about 0.23 ms for each 10 ms of microphone (2.3% of one core of the cloud container, `-O2`) and
10 ms of delay. The `mic-test` lab speaks for 12 s in simulated rooms (run 2027-01-01):

| speaker in the microphone | bare loop: loud for | guard alone | as the game does it | the voice's SNR |
| --- | --- | --- | --- | --- |
| headphones | 0 s | 0 s | 0 s, no howl | 29 dB |
| -12 dB | 0 s | 0 s | 0 s, no howl | 19 dB |
| 0 dB (a laptop) | 10.6 s | 0.13 s, then quieter | 0 s, no howl | 12 dB |
| +6 dB | 10.9 s | 0.18 s, then stopped | 0 s, no howl | 8.5 dB |
| +12 dB | 11.4 s | 0.22 s, then stopped | 0.03 s, no howl | 5 dB |

In voice chat, with the game's sound as loud as the voice out of a laptop's speaker, 51 dB of it goes
while the player is silent, and the voice keeps its level within 0.5 dB.

## Security (M17i)

An internet game needs three things a LAN game does not: only the players a matchmaker let in may
join, nobody can read or change what they send, and a host stays up when strangers hammer it.
Everything here is off by default, and a node with it off sends the same bytes as before (every
plain lab digest is unchanged).

- **Connect tokens** (`net/token.hpp`). A matchmaker (a game's login service, M17j) holds a master
  key; each host's key is derived from it by the host's id (`host_key`, keyed BLAKE2b), so a host
  never holds the master. For each player it seals, with XChaCha20-Poly1305 under that host's
  key, the client's id, two fresh session keys (to the host, to the client) and 32 bytes of the
  game's own; the host id, the expiry and the game's protocol are bound to it as associated
  data. The client gets the sealed part (160 bytes) with the keys in the clear (248 bytes in all,
  `token_write`); the sealed part rides in the padding of its connection requests and responses.
  Times are on the matchmaker's clock (`NodeSecurity::clock_offset_us`).
- **The host's checks.** A request is weighed by the flood guards first, then its token opened
  with the host's key; a token for another host, another game or a past expiry is refused. A
  token is used from one address only: the host remembers the last 256 tokens it saw by their
  tag, so the same token from another address (a stolen one) is refused, as is a second
  connection by a client id already in. The challenge's cookie is bound to the token.
- **The sealed wire.** Once connected, a secure peer's accept, deny, payloads and disconnects are
  sealed: a payload's session tag carries the low 32 bits of a 64-bit packet counter (the
  receiver widens it to the one nearest the newest it opened, 2^31 either side) and its first 9
  bytes (protocol, type and the counter's bits) are the associated data; a disconnect carries the
  whole counter in the session key's place, and it, the accept and the deny take their first 13
  bytes as the associated data. Everything after is encrypted, and a 16-byte tag follows. The nonce is the counter and the packet's type, so no nonce is ever used
  twice under one key. A receiver keeps a window of the last 256 counters: a counter seen
  before, or too old, is a replay and dropped before it is opened; one that does not open is a
  forgery. Either way the connection is untouched.
- **Flood guards** (`NodeGuards`, `default_guards()`, 0 turns each off): a token bucket per address
  (256 by hash) and one for all handshakes together, so a stranger's flood costs it a hash and a
  compare; and a bucket per connected peer for its payloads, so a client with a good token
  sending far more than any client does is dropped down to its rate (`NodeStats::flooded`).
- **Keys stay out of the tree.** `key_from_env` reads a key as 64 hex digits from a named
  environment variable (on CI, a GitHub Actions secret mapped into `env:`) and names the variable
  when it is missing or malformed; `crypto::wipe` clears one when it is done. A lab or a test
  derives its keys from its seed; a real host draws its token's randomness from the system
  (`os_random_bytes`).
- **The crypto** is Monocypher 4.0.2 (BSD-2-Clause or CC0), downloaded from its release archive
  by `cmake/Crypto.cmake` and compiled into `ge_net`; only `net/crypto.cpp` includes it.

Measured (`make lab LAB=net-link ARGS="--clients=8 --seconds=10 --secure=1"`): each preset
secure under every attack at once (each second: 20 forged tokens, 20 stolen ones, 50 replayed
payloads, 50 forged ones, 4000 requests from 64 addresses, one client sending 3000 packets),
against the same preset plain:

| Preset | rtt ms (plain) | loss (plain) | events | bad tokens | stolen refused | replays refused | forgeries refused | answered |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| lan | 33.3 (33.3) | 0.00% (0.00%) | all, in order | 19097 | 199/199 | 499/499 | 499/499 | 0 |
| broadband | 46.4 (47.1) | 0.19% (0.16%) | all, in order | 19071 | 198/199 | 496/499 | 497/499 | 0 |
| wifi | 74.4 (74.5) | 0.80% (0.79%) | all, in order | 19006 | 200/199 | 498/499 | 493/499 | 0 |
| mobile | 125.3 (125.9) | 1.80% (2.44%) | all, in order | 18918 | 199/199 | 500/499 | 493/499 | 0 |
| bad | 237.7 (237.4) | 4.77% (6.06%) | all, in order | 18617 | 199/199 | 535/499 | 479/499 | 0 |
| awful | 468.8 (471.9) | 15.70% (14.40%) | all, in order | 16630 | 187/199 | 540/499 | 445/499 | 0 |

The rest of the flood (about 21000 of 40132) was throttled before its token was looked at, and
the loud client lost most of its 30000 packets to its bucket. A refused count under what was sent
is the network's loss on the way; replays over what was sent are the network's own duplicates,
which the window refuses too. The sealing costs nothing the host's bandwidth shows (501 kbit/s
both ways on `lan`).

Not yet built: the matchmaker itself, handing out tokens over HTTPS (M17j); voice frames sealed
the same way (they ride a session's payloads, so they are sealed when the session is); a key
rotated during a long session.

## The simulated network (M17a)

`SimNetwork` is a network of nodes with simulated addresses, on a virtual clock in
microseconds. Every directed link has its `LinkConditions`:

| Field | What |
| --- | --- |
| `latency_ms` | one way |
| `jitter_ms` | added to each packet, uniform in [0, jitter] |
| `loss` | the long-run share of packets dropped |
| `burst` | the mean length of a run of drops, packets (1 = independent drops; more = a Gilbert–Elliott chain with the same long-run loss) |
| `duplicate` | the share of packets delivered twice |
| `reorder` | the share of packets held back `reorder_ms` so later ones overtake them; with none, jitter never reorders (a link is a queue) |
| `bandwidth_kbps` | the link's rate (0 = unlimited): a packet waits for the ones before it to be clocked out |
| `queue_ms` | how long the queue may grow before a packet is dropped at its tail |
| `stream` | the link is a stream (TCP): nothing is lost, doubled or reordered; a packet the line drops arrives a resend timeout later (three latencies and two jitters, 200 ms at least) and every packet behind it waits (head-of-line blocking); a full queue makes the sender wait instead of dropping |

Every fate (dropped, delayed, duplicated) is drawn from the network's seeded stream in the
order the packets were sent, so the same seed and the same sends give the same deliveries, and
a session over it is a golden. Named presets (`lan`, `broadband`, `wifi`, `mobile`, `bad`,
`awful`) are the conditions the labs sweep.

**NATs** (`sim_add_nat`): a node can sit behind a NAT of any RFC 4787 kind, its datagrams leaving
from the NAT's public node on a mapped port and arriving only through the NAT's filter; a mapping
lives `mapping_us` after its last datagram out, and a port forward lets anyone in to one inside
address. What a NAT refuses is counted in `nat_dropped`.

**Fake traffic** is a node that sends a mix of messages at a rate (`TrafficMix`: so many bytes on
so many channels so often), so a link can be loaded to its edge and the numbers read.

**Bots over the network** (M17k): a game's bot is a pilot; over the simulated network it plays
as a remote client (its inputs up the link, the snapshots down), so the prediction, the
corrections and the bot's own decisions (`ge::ai::Why` records, M16) are measured under each
preset, headless and deterministic.

## Anti-cheat (M17l)

The engine's answer to cheating is that a client is never trusted with anything it could
lie about, and every claim it does make is checked against what the deterministic step allows.
It is built from the layers above, not bolted on:

- **The server's word.** In a server game a client sends inputs and the host steps the world
  (M17f); a client claims only what its game names (in the free ride, nothing but its controls).
  A speed hack or a teleport on the client changes only its own prediction, which the next
  snapshot corrects.
- **Inputs checked on arrival.** Every axis in range and on the control tape's grid, at most one
  input a step, none from a step the host has not reached, and a client sending faster than
  its tick is rate-limited and then dropped (the flood guards of M17i).
- **Nothing hidden is sent.** Interest management (M17f) decides what each client receives, so
  a wall hack or a map hack has nothing to read: what a player must not see never leaves the
  host.
- **The same step everywhere.** In lockstep and peer games the step's digest is the check
  (M17g): a peer whose state differs is out on the step it differs. Where peers own their own
  bodies, a position or a speed beyond what the step can reach from the last one is refused.
- **Replays as audits.** A score, a ghost or a record is accepted only after the server replays
  its input tape and reaches the same digest, which is what the engine's determinism (G1)
  buys: a forged score cannot also forge the run that would have earned it.
- **Bot-likeness.** M16's humanness numbers (reaction times, input noise, the shape of a turn)
  score how machine-like a player's inputs are; a flag goes for review, not an automatic ban.
- **Integrity and identity.** Packets are sealed with AEAD under the connect token's keys
  (M17i), so a forged or replayed packet is dropped; reports and bans are kept on the account
  in `ge-service` (M17j), not on a machine id.

Not in scope, by design: kernel drivers, scanning the player's machine, or obfuscation. They
are an arms race the engine does not enter, and the checks above hold without them.

**Built (M17l, first part): the guard.** `engine/net/guard.hpp` is the checks on arrival, set on a
replication server (`ReplicateServer::guard`). A game names its input's fields (offset, size,
signed, range, grid step). Each new input is checked as it arrives:

- A field off its range is clamped and flagged. A field off its grid is snapped to the nearest
  step and flagged.
- More new inputs over a two-second window than it has ticks, past a slack of 12, is a flood. The
  server still applies one input a tick.
- A view past the server's tick by more than two ticks is held to the server's tick and flagged.
- `guard_motion` judges a peer game's stated places, a step at most a tick.

Each flag adds its weight to a score that loses 1 a second. Past 40 the client is out, which the
game reads. `guard_trial.hpp` runs honest players and five cheaters over a link, and the `cheats`
lab runs it on every preset. Every cheat is out within two seconds, the teleporter at its sixth
40 m jump. No honest player is flagged, even on `awful`. No cheat moves a mover faster than full
stick.

**Built (M17l, second part): what is refused before the game.** The trial's connections are sealed
with a connect token's keys (M17i), and its server sends each player only those within 45 m
(`interest_radius`). Three more cheaters play:

- The replayer sends its own sealed packets again: the newest, and one half a second old. The
  replay window refuses both.
- The forger sends its newest packet with the counter moved on and a byte of the input changed.
  It does not open.
- The fisher plays honestly and reads every row it is sent, looking for players out of its sight.

The node counts what it refused for each peer as well as in total (`Peer::forged`,
`Peer::replayed`). A link's duplicates are counted there too, so the guard does not score them.
On every preset the server refuses each bad packet that arrives, and none reaches the guard. No
player is ever sent a row past its sight.

**Built (M17l, third part): the seat astray.** In lockstep there is no server to trust, so a peer
that changes its own state (a cheat, or a broken build) shows up as a desync. Once a peer holds
every seat's digest for the desync's step, it names the ODD SEAT: the one seat whose digest
differs from all the others', which agree (`LockstepDesync::odd`, `judged`). The honest peers
then know whom to leave out, and the peer astray knows it is the one. With two seats, or with two
or more seats astray, nobody is named. In the `net-lockstep` lab a desync planted on seat 1 of the
four-seat strategy game is named by all four peers on every preset. The two-seat fighting game
catches it but names nobody.

**Built (M17l, fourth part): runs checked by playing them.** A run sent to a server (a ghost, a
record, a hub's run) is a tape of inputs whose log records the digest it plays to.
`play::play_audited` plays the tape on a fresh run of its setup, every step, and hands the run
back only if it reaches that digest. A tape changed after it was recorded, or one with no digest,
is refused. What the run scored is read off the run itself, never taken from a claim. Fall Line's
hub reads its runs this way, and `tests/fall_line_hub_runs_test.cpp` refuses the bot's race with
one stretch of steering turned the other way.

**Built (M17l, fifth part): bans on the accounts.** A guard that puts a player out writes its
verdict (`guard_verdict`), and the match report carries it per player (`ReportPlayer::flagged`,
report version 2; a report with nobody flagged stays version 1). The accounts master takes a
flagged player from a trusted server's counted report as a ban of 14 days from the match's end,
and that match adds nothing to the ladder. While the ban lasts, signing in, a login code and a
ticket are refused with the days left. Bans are derived from the reports log, so a restarted
master keeps them (`docs/accounts.md` § Bans).

**Built (M17l, sixth part): the classic server's speed check in the report.** Shooter's Edge's
classic move already cuts a command that claims more time than passed (`speed_check`, a bank of
500 ms for a stall's burst); the cut is now counted per player (`ClientSlot::speed_cut_ms`). The
cheat watch (`games/shooters_edge/games/q1/net/qw_cheats.hpp`) reads it once a second and raises a
`flood` flag on the engine's guard (`guard_flag`, a game's own check scored like the guard's) for
more than 50 ms cut; five such seconds put the player out, and the match report's `flagged` names
it. The `se-cheats` lab: clocks 10% and 50% fast are out six seconds in; an honest player, a clock
3% fast, a two-second stall's burst and a bot are never out.

**Built (M17l, seventh part): the aim spread, a bot-likeness number.** A person's aim wanders
over a target; an aim bot puts its line on the same point every time. `genres/shooter/aim_spread.hpp`
samples, each frame a player holds the attack, where its line crosses another living player's
box (edge to edge, -1..1 across and up), and keeps the spread of those points. The classic server
keeps one per player and the match report carries it as the `aim_spread_min` column (thousandths;
-1 under 30 samples). It is shown, not judged: nothing is banned on it, since a steady hand at
range is tight too. The `se-aim-spread` lab: aim bots on the head and the middle read 0.000, a
hand on a mouse 0.63, a flicker 0.77, and the server's own bots in a match 0.48 to 0.73.

## Pressure tests (M17m)

The simulated network runs on virtual time, so an hour of play takes seconds and every run is
seeded and replayable. `engine/net/stress.hpp` and `ge net stress` push the fake-traffic session
(`traffic.hpp`) until something breaks:

- **Ramps.** One knob of the links (loss, the burst a loss comes in, latency, jitter, or the
  bandwidth taken down) is raised step by step until the session breaks a bound, then bisected
  between the last step that held and the first that broke. The bounds (`StressBounds`): every
  client connected and none dropped, the inputs' one-way p95 within 250 ms, at least 85% of the
  snapshots delivered, every reliable message delivered in order by the end of the drain, the
  reliable messages' p95 within 1500 ms. The racing mix of eight clients from broadband breaks
  at 14% loss (snapshots), bursts of 56 drops at 5% loss (a reliable message, as a burst nears
  the five-second timeout), 250 ms of latency or jitter (inputs late), and 54 kbit/s a link
  (snapshots).
- **Chaos.** A script (`ChaosStep`s on the traffic plan) changes the session as it runs: a link's
  conditions changed and restored, the host's process lost and started again, a client's port
  rebound as a NAT does, a client's clock run fast or slow. Clients that lose their connection
  wait a second and try again, three times. Eight scripts (flap, partition, host-lost,
  host-restart, rebind, skew, burst, collapse) each name how they must end: every client
  connected (a flap, a burst and skewed clocks without even a drop) or, the host gone for good,
  every client timed out; never stuck connecting, and never a host slot kept for a client that
  is gone. On a plain session a rebound port costs a reconnect: a node knows its peers by
  address, nothing in a plain payload proves who sent it, so the host hears the client's new port
  as a stranger until the old connection times out. A sealed session (M17i) keeps the
  connection: a sealed payload from an address no peer has is tried, behind the strangers' guard,
  against each connected peer's key inside its replay window, and the peer it opens under moves
  to the new address (`rebind_peer` in `node.cpp`, counted in `NodeStats::rebound`). Only the
  session's key can move a peer, so a stranger's payload, or an old one replayed, moves nothing.
  The `net-chaos` lab runs every script sealed too (`--secure=both`), and its sealed rebind ends
  with no drop; `ge net stress --chaos=rebind --secure` says the same.
- **Soak.** A session runs for hours of virtual time with the latencies summed instead of kept,
  and what the simulated network and every node hold (their buffers' capacities, `sim_held_bytes`
  and `node_held_bytes`) is sampled: the second half's peak must be the first's. An hour of 32
  clients runs in twelve seconds; the host's packet sequence wraps twice and the reliable
  message ids (events at 40 Hz) twice, every reliable message whole.
- **Fuzzing.** Beside an honest session, datagrams made or mutated each tick go on the wire
  (copies of packets in flight with bits flipped, cut short, run long or spliced; the game's own
  header over garbage; a flood of requests and responses with made-up cookies; payloads with
  guessed keys and messages of any shape), and every one is also run through the parser on its
  own. From strangers' addresses the honest session never notices: a million datagrams in
  2.5 s, the made-up cookies refused, no slot given away. Spoofed from a peer's own address, a
  mutated copy of its real packet carries its real key, and some break the connection: payloads
  are not authenticated on a plain node, and the `net-fuzz` lab's spoofed row counts it. On a
  secure node (M17i) every one is a forgery that does not open, and the connection is untouched.

- **Load.** Many full sessions run in one process on one simulated network (`run_load`): each
  host with its clients connected, inputs up, snapshots down, reliable events both ways, then a
  drain. Each host's update, its messages read, its sends queued and its flush are timed by a
  clock the caller passes (`LoadPlan::clock_ns`; the net module reads none), so the counts are
  the digest and the times are measured. In the debug build with ASan, a host of 32 clients on
  the action mix steps in about 0.4 ms whether it is alone or one of 32 in the process; 32
  sessions (1,056 nodes) take 91% of a 60 Hz tick, every client connected and every reliable
  event delivered. The first run found the simulated network finding each datagram's socket in
  a list, so a host's step grew from 0.41 ms alone to 1.26 ms beside 31 others; the sockets are
  now indexed by node and port (`SimNetwork::socket_at`) and the step stays flat. The `net-load`
  lab charts the step against the sessions; `ge net stress --load=<sessions>` prints one line.

- **Bots as the load.** A game's own bots play as clients on its servers, so the load is its own
  traffic: Shooter's Edge's `se-load` lab runs matches of bots (`run_team_match`: every bot a
  classic-protocol client over the simulated network) on many servers, for each count of players,
  and times the server's frame apart from the bots' thinking (`TeamMatchOptions::clock_ns`). The
  counts (frames, frags, bytes, each match's digest) are the digest; the times are measured. In
  the debug build with ASan, on the fixture halls, the server's frame takes 1.0 ms with 2 players,
  1.7 with 4, 3.5 with 8 and 7.9 with 16 (p99 13.8 ms, at the 13 ms frame's edge), and the
  wire carries 15, 43, 148 and 397 KB/s. The release build's figures are still to be measured.

## The tools

| Tool | Lands | Answers |
| --- | --- | --- |
| the `net-link` lab | M17a | Under each condition preset: what round trip, jitter and loss did the links measure, did every reliable message arrive once and in order, how late, at what bandwidth and how many resends; a chart of the round trip and the loss over time, and the capture attached |
| the `net-quiet` lab | M17t | What does a link cost when little or nothing is said on it (idle, a listening client, a game's two-way traffic, that with a reliable line a second), at each pump interval from 2 to 50 ms: the client's bytes and packets a second, the share of packets with no message, the round trip each end measured against the link's own, packets counted lost and lines sent twice (both must be none) |
| capture (`capture.hpp`) | M17a | Every packet a node sent and received, with its time, as a pcap file |
| `ge net inspect <pcap>` | M17b | Every packet decoded: type, sequence, acks, each message's channel and size |
| `ge net stats <pcap>` | M17b | Per peer: packets and bytes each way, round trip, loss, resends, bandwidth over time, charted |
| `ge net sim` | M17b | A session of fake-traffic peers over chosen conditions, its numbers and its capture, no game needed |
| traffic mixes (`traffic.hpp`) | M17b | The fake traffic shaped like a kind of game: racing, action (fast inputs, big snapshots), rpg, world (a busy shared world), lockstep (inputs and turns, no snapshots); `--mix` on the lab and on `ge net sim` |
| `net-link --transport=tcp`, `--mix=download`, `--budget` | M17c | The same sessions with every link a stream (what head-of-line blocking does to the round trip and the resends), a 64 KB message to every client every two seconds checked whole byte for byte, and every connection held to a send budget; `ge net sim` takes the same flags |
| a live node's capture | M17b | A game points its transport at a `Capture` with a size limit and saves it (`save_capture`) when a session ends or the player asks; the tools read it like a lab's |
| `net-link --secure=1` | M17i | Every preset again with connect tokens, sealed packets and the flood guards, under every attack at once (forged and stolen tokens, replayed and forged payloads, a flood of requests, a loud client): the round trip, loss and bandwidth against the same preset plain, what the host refused of each attack, and that it answered none; a chart of the attacked round trip less the plain one. `--attack=0` measures the cost of sealing alone |
| the `net-session` lab | M17d | A 32-player lobby on a dedicated host under each preset: everyone joins and picks a team, chats to all, to the team and to one player, one floods; the leader kicks one (whose return is refused), another is cut for six seconds and comes back to its seat, then the settings, the start and the return. The table checks every chat copy delivered, every player list the host's, the kick, the ban and the seat kept; the seats are charted and the pings drawn as boxes |
| the `net-reach` lab | M17e1, M17e2 | Every pair of NAT kinds (none, full cone, restricted, port-restricted, symmetric) under each preset: the path each pair took (direct or relayed, against the one RFC 4787 predicts), how long it took, a reliable message each way; STUN from behind each kind; the connect times as a heatmap; a router speaking each of PCP, NAT-PMP and UPnP opening, renewing and closing a port that lets a client straight in |
| the `net-replicate` lab | M17f | 32 clients each steering a mover and a crowd the game moves, under each preset: the bytes each client is sent a second, how often and how far a prediction is corrected, the snapshots lost or left without a baseline, the rows a budget starved, the inputs repeated, and how far the server's rewind lands from what each client drew; the bandwidth charted over the run, the rewind gaps as boxes |
| the `net-lockstep` lab | M17g | Four strategy seats in lockstep turns and two fighting seats with rollback, under each preset: how often a peer waits, an order's and a pad's time to be felt, the bytes a peer sends, rollbacks a second and their depth, agreement; a desync planted on one step named on that step; progress charted, latencies and depths boxed |
| `ge net sweep` | M17f2 | A replicated world run once a value of one knob (a rate, the interpolation, the input backup, the tick, a link condition, a drop pattern): bytes each way, view delay, corrections, dropped snapshots, starved rows, rewind gaps, and the cheapest value within reach of the best |
| the live tap and `ge net watch` | M17f2 | A RUNNING game's or server's datagrams mirrored to a loopback port: each connection every second, then saved as a capture and measured as `ge net stats` does |
| fake conditions (`transport_fake`) | M17f2 | A live game's sends delayed, jittered and dropped (or dropped in a pattern) as a bad link would, for playing an experiment by hand |
| the `net-predict` lab | M17n–M17q | Clients predicting over each preset: the prediction's error against the server, corrections a minute and their size, the drawn path's jerk, the view delay, the server's input queue against its target, charted over the run |
| the `voice` lab | M17h | Four talkers on four routes through a host under each preset: every voice reaching exactly the listeners its route names, the frames played, rebuilt from FEC, concealed, late and dropped, the playout delay and the mouth-to-ear latency, the bytes each way; against the same frames decoded with nothing lost, the segmental SNR and the level; the worst presets again with FEC off; the delay charted, the latencies boxed, one client's ear charted, each preset's mix as a WAV |
| the `accounts` lab | M17j | Sign-ups, logins (a wrong password refused, a brute force throttled), friend requests, presence and an invite, against the service on the simulated network |
| the `cheats` lab | M17l | Each scripted cheat (speed hack, teleport, input flood, off-grid or future inputs, forged and replayed packets, fishing for hidden state, a planted desync, a forged score or ghost) caught or refused; honest bots under every preset raising no flag |
| `ge net stress` and the `net-stress` lab | M17m | Each link knob ramped to its breaking point for a traffic mix, the bound it broke and the latencies charted against the knob; a soak's memory charted over an hour of virtual time; `ge net stress --chaos=all --soak=3600 --fuzz=1000000` runs every pressure test at once |
| the `net-chaos` lab | M17m | Each chaos script over a session: how every client ended (connected, timed out, stuck), the drops, the reconnects and how long they took, the host's left-over slots; the clients connected charted through each script |
| the `net-fuzz` lab | M17m | A million fuzzed datagrams beside an honest session, from strangers and then spoofed from the peers: how many parsed, what the host refused and why, whether the session noticed; its round trip charted with the fuzz and without |
| the `net-load` lab | M17m | Many full sessions in one host process: every client connected, what was sent and delivered, the reliable events whole, the memory held; each host's step timed (mean, p99), every host's steps in a tick against its budget, charted against the number of sessions |
| Shooter's Edge's `se-load` lab | M17m | The game's bots as classic-protocol clients on many of its servers: each server's frame (mean, p99, worst) against its players, the bots' thinking apart, the bytes on the wire, how many servers one core holds |
| the `net-play` lab | M17k | The game's bots as remote players under each preset: the corrections, the divergence, the bandwidth |

## Fall Line

The demo game is the pilot, once the engine's rows are done (M17k): its desktop version's free
ride played together over a dedicated server, with a lobby before the session where each
player picks the map and their skier, and the host starts it. Races are not part of it. What it
uses, so G4 holds: the free ride (up to 32 skiers on one mountain, the server authoritative,
each client predicting its own skier and interpolating the others), the lobby,
teams for the hunt, chat, private messages and voice, and an account with friends to invite. Its message ids, its snapshot's fields and
its lobby settings will live beside its other code, in `games/fall_line/` (M17k, open).
