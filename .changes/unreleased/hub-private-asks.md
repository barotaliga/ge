---
type: Fixed
title: A hub kept to this machine lists servers from the internet
---

With `hub_ip 127.0.0.1` the hub asked the masters and the servers from an address nobody outside this machine can answer, so its list stayed empty. It now asks from every address, and `hub_ip` only decides who can open the pages. The TV nodes such a hub starts stay on this machine too.
