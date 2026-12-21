---
type: Added
title: Bot training reads recordings from web addresses
---

`secli bots train` takes web addresses beside folders and `archive:` items: a recording, a zip of recordings, or a web page whose links to recordings (a folder listing, a demo site's page) are each fetched and read the same way. Nothing is written to disk but the rows, and an address already fetched is not fetched again.
