---
type: Added
title: A demo master: servers send their recordings to one hub
---

A dedicated server with `sv_demo_master <address>` sends every recording it keeps to that hub, signed with the server's own key and retried until taken. The hub (`sehub --archive=<dir> --demo-servers=<file>`) keeps a recording only from a listed key with a good signature, inside its per-server caps, read whole as a demo and named by its hash, and logs every attempt. `setv --source=hub:<address>` shows the hub's demos as one playlist per server.
