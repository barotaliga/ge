---
type: Changed
title: One wildcard matcher for file search, chat filters, votes and server lists
---

The file search, the chat filters, the vote lists and the server's macro and map filters now share one wildcard matcher (`*`, `?`, optional `\` escapes and case folding), held against a brute-force definition in its test. A pattern that ends in a lone `\` with escapes on now matches nothing instead of a literal backslash, and a vote list's `?` now stands for any one character.
