---
type: Added
title: Our client's own clock in the server's recording of it
---

A server writing every player's own recording (`sv_demo_pov 1`) now asks our client for its clock: with each move the client says when it took in each packet and made each command. The server's file of that player is then his own recording whole, byte for byte, times included, and packets lost on the way are left out as his own file leaves them out. Classic clients send nothing and keep the server's estimate.
