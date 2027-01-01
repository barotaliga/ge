---
title: A hub's page opens nothing but its own hub, and a listener's "up" says nothing about https
date: 2027-01-01
scope: engine/hub/carry.hpp,engine/hub/watch.cpp
concepts: [hub, websocket, https, mixed-content, relay, back-pressure]
---
A page on https may not open `ws://` anywhere, so a stream goes through `/live/` (carry.hpp), the address
made whole by the page. Trials on localhost never show it: try a page behind a TLS proxy. A byte
carrier bounds what it reads by the room on the other side (`read_budget`) from the first byte, the
handshake too: a node that answered and sent at once lost what came after the head.
