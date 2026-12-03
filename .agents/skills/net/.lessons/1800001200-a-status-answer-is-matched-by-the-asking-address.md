---
title: A status answer is matched by the address that was asked, and a quiet console usually means the server was gone
date: 2026-12-03
scope: games/shooters_edge/q3/net/q3_browse.cpp, games/shooters_edge/q3/net/q3_net_server.cpp
concepts: [server-browser, status-answer, info-answer, heartbeat, flood-limit, interop-script]
---

A classic client prints a status answer only when it comes from the exact address it asked, and
prints nothing at all when no answer comes: no timeout line. When an interop script's capture
shows an empty console, check first that the server process outlived the script (a `timeout`
round it shorter than the client's start-up, or a slow step between the two, kills it silently
and its log is empty too), then probe the port with three lines of a UDP script before reading
any protocol code.

The info answer hands the asker's challenge back as its first pair; a list drops an answer whose
challenge it did not send. The status answer puts the challenge in the server info only when one
was sent. Answers go out under a bucket (a burst, then a trickle): an ask costs a forged sender
nothing, so the server must not answer each one.
