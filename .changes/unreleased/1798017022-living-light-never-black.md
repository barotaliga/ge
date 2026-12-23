---
type: Fixed
title: The living light never leaves a black patch where no tile was worked out
---

A pixel that asks its sheet where no face lay is lit as the nearest tile of that sheet (`ge::relight::lent_table`, tiles marked `kLent`). Only a face with no sheet at all takes no light.
