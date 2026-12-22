---
type: Security
title: The login throttle counts an address whatever port it asks from
---

Wrong passwords and login codes hold the address they came from, but the address was counted with its port, so each new connection started afresh. The account service and the hub's Account page now count the address alone (an IPv6 one by its /64), forget it when the throttle's window is past, and read the proxy's own word in `X-Forwarded-For`, not what the sender wrote before it.
