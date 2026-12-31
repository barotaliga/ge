---
type: Added
title: The metadata command writes into a game's own demos
---

`replay metadata --embed` puts a demo's description into the demo itself for every game whose reader can write its format (`DemoReader::embed`), not only into a `.ged`. Where it cannot, it says why and suggests `--write`.
