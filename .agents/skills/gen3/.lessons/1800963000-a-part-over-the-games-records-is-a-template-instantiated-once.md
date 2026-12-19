---
title: A part that holds the game's records moves as templates over a Records struct, instantiated once
date: 2026-12-18
scope: kits/gen3/server_message_impl.hpp
concepts: [records, template, explicit-instantiation, forward-declaration, server-message, move]
---

The server messages carry the game's entity and player states, so they move as templates over a
`Records` struct (two types, a width, four static codec functions). The definitions sit in an
`_impl.hpp` that only the game's one file includes, followed by explicit instantiations written at
global scope (`template bool ge::gen3::read_server_message<Q3Records>(...);`); everyone else
includes the declaring header, so compile times stay as they were. The game keeps its old names as
aliases and inline wrappers (`using Q3ServerStream = ge::gen3::ServerStream<Q3Records>`), which
leaves its ~70 callers untouched; only the moved constants are renamed in them. A caller's forward
declaration `struct Q3ServerStream;` breaks against an alias: declare the kit template and the
records struct instead, then the alias. A toy codec in the kit's test must respect what the kit's
primitives allow: `write_time` only counts up.
