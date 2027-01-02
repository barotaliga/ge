---
type: Added
title: A competition server from a template
---

`secli host templates` lists ready servers for the modes leagues play: QuakeWorld with KTX or without a mod (1on1 to 10on10, clan arena, wipeout, midair...), Quake II, Quake III, Team Arena and CPMA. `secli host new ktx-4on4 --name="Our league" --map=dm3 --rcon` writes one as a config with your words in it, makes up the passwords in the file and says how to start it. A Quake II server's config may now set `sv_overtime`.
