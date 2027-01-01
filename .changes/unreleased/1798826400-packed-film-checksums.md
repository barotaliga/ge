---
type: Added
title: A packed film knows when it is damaged
---

`movie_pack` writes a list of the film's files with a checksum each into the `.gesz`. A film that lost or damaged a file on the way says which as it starts, and so does `movie check`. It also remembers which version of the game's own files it was made with, and tells a player who has another.
