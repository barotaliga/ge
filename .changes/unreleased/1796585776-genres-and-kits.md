---
type: Changed
title: genres/ holds only the genres; the other plugins are kits in kits/
---

`genres/` now holds only real genres (`shooter`, `racing`). Every other plugin moved to `kits/`
as a kit: the classic map and model formats (`brush`, `morph`), the engine's own level
format (`rooms`), the first-person move (`move`), the QC VM (`progs`), the shooter's bots
(`shooterbots`), the generated ski mountain (`mountain`) and the bodies on it (`skier`,
`snowmobile`, `helicopter`, `paramotor`). Nothing else changed: the targets (`ge_<name>`), the
namespaces, the include spelling (`"brush/read.hpp"`), the skills and the licences are the same,
and the installed headers keep their places.
