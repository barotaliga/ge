---
type: Changed
title: Servers on demand have a range of ports for each game, show the ones in use and one empty one, and can open the ports on the home router
---

`sesv --scale` used to hold one port for each game. It now holds a range (`scale_port "27500-27507"`), and each port is always the same server, so friends find each other at the same address. The server lists, the masters and the hub show the servers in use and one empty one, which sleeps until somebody joins it. A `scaling.cfg` with a single number in `scale_port` runs one server of that game until it is given a range. `scale_open_ports 1` asks the home router to open every port of the file, for servers that sleep as well, and closes them at the end. `sv_open_port` now works on routers that check which machine asks over UPnP or PCP.
