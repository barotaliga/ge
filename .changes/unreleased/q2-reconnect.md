---
type: Fixed
title: Joining a Quake II server again from the same window no longer drops at once
---
`reconnect`, or `connect` to a server again, used to drop the new join as it signed on
("the server ended the connection"), because the last join's end was still remembered.
