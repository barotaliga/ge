---
type: Fixed
title: a silent connection no longer holds a web player's or viewer's place
---

A connection to a forward's or a TV's web port that never finished its handshake was kept for good, so a handful of them could keep every web player out of a forward. Both now drop a link whose handshake is not whole within ten seconds.
