---
type: Added
title: The game fetches what .qwz demos need
---

Play a `.qwz` demo without having Qizmo, and the game asks in a small box, as it does when you quit, whether to download it: about 300 KB from a web archive, once. It checks that the file is the real one, keeps the two files it needs in the folder `qizmo` in its data folder, and plays the demo. Four sites are tried in turn; if none has it, the game shows which folder to copy the two files to. Nothing is downloaded unless you say yes. `secli demos fetch-files` does the same from a terminal, and `demo_qizmo_url` holds the addresses.
