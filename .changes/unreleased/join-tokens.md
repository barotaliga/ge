---
type: Added
title: The master hands out connect tokens for secure joins
---

The account service answers two new asks: `host_key`, which gives a game server the key its node opens connect tokens with once the server proves its own key, and `join_token`, which gives a signed-in player a connect token for one server and one game, good for 30 seconds and naming the account. A server's node sealed with that key takes a player who holds the token and refuses one who does not.
