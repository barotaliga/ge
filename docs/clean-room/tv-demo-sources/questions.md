# tv-demo-sources: questions

The engine's TV (engine/tv, with engine/net's stepped HTTP client, engine/vfs's zip entry unpacker
and the engine's JSON reader) gains demo sources: recordings kept on the web (an Internet Archive
item, a GitHub repository, a hub's demo archive) offered to a node's viewers as playlists to browse,
each recording fetched only when a viewer first picks it, and kept in a cache folder. A game gives
the file endings that are its recordings and any packed archive kinds of its own (an archive read by
a small head, a directory and per-entry unpacking), and which of those a recording player opens
whole. Every test of the sources must stay unchanged.

1. Which source addresses are read, and what does each give?
2. Which files are recordings, and how is each recording's key made?
3. How does a listing start and step, and how is a hub listed page by page?
4. How is an archive item's metadata read?
5. How is a repository's tree read?
6. How is a hub's demo list read?
7. Which archives are opened and which are taken whole?
8. How is an archive opened over ranged requests: a zip, and a game's own packed kind?
9. How is a zip's directory read into recordings?
10. How are the playlists made from a listing?
11. How is one recording fetched and unpacked?
12. How does the node's hold add a listing's playlists and recordings?
13. How does the hold serve what viewers ask for?
