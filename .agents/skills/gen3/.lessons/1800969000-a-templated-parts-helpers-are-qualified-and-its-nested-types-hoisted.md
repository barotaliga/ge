---
title: A templated part's helpers are called by their namespace, and its nested types are hoisted out
date: 2026-12-19
scope: kits/gen3/server_end_impl.hpp, kits/gen3/server_end.hpp
concepts: [template, detail-namespace, adl, nested-type, explicit-instantiation, server-end]
---

When a game's file of helpers in an unnamed namespace becomes an `_impl.hpp` of templates, the
helpers go into a named detail namespace (`server_end_detail`), and every call to them from the
public templates must name it (`server_end_detail::send_snapshot(...)`), constants included
(`server_end_detail::kStringPiece`): argument-dependent lookup searches the namespaces of the end
and of the game, never the detail one. Calls the other way (a helper calling `server_drop`) need
nothing, as the public templates are declared in the header first. Types that were nested in the
old structs and that callers name (`Q3ServerEvent::Kind`, `Q3ServerEnd::Challenge`) are hoisted to
plain types (`EventKind`, `ServerChallenge`) with a `using` inside the template: the game's aliases
keep working, and the kit's own code never writes `typename ServerEvent<G>::Kind`. Explicit
instantiation is needed for the public templates only; the helpers they reach come with them. A
moved part's `std::span(array)` deduces a fixed extent that a template parameter `std::span<T>`
will not take: write `std::span<typename G::Command>(moves)`.
A GPL kit test that checks addresses the way an MPL test already does (the same private blocks,
one CHECK line each) fails CI's `gpl-tree` on the MPL file, which local precheck may not reach:
write the cases as a table of your own addresses, and run `node tools/similarity.mjs tree`.
