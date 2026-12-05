---
type: Added
title: Quake III Arena's bots read their characters, weights, items, weapons and chat
---

The Quake III Arena bot library reads the bot files from the player's pack: each bot's character at its skill, its fuzzy weights for items and weapons, the item and weapon lists (as data, so a remix can hand its own), and its chat with the shared synonyms, random lines, match templates and replies. A bot chooses the item it wants most for the way there and avoids what it just took, picks the weapon to fight with, and says and answers lines as the original bots do. The `se-q3-aas` lab sends a bot item to item on a real map for 90 seconds.
