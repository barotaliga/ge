---
title: A socket bound to every address does not know its own, and a loopback trial never shows it
date: 2027-01-02
scope: engine/net/portmap.cpp, engine/net/udp_socket.cpp, engine/server/router.cpp, engine/server/router_ports.cpp
concepts: [portmap, upnp, pcp, bind-any, local-address, router]
---

`transport->local` of a socket opened on `0.0.0.0` is `0.0.0.0`. A UPnP AddPortMapping or a PCP MAP
carries this machine's own address, and a router refuses one that is not the asker's, while NAT-PMP
carries none and works: so `sv_open_port` passed every test (the simulated sockets and the loopback ones
are bound to one address) and failed on many real routers. Ask the system with `udp_route(to, own)`: a
UDP socket connected to the router, nothing sent. Whatever goes into a message as "my address" needs a
test with a socket bound to every address.
