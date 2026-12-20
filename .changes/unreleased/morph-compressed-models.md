---
type: Added
title: Compressed vertex models, skeletal models, and models named in skin files
---

The model kit reads compressed vertex models (base frames with small offsets from them) into the same view as the third family's models, refusing damaged files, and writes fixture files of the format. The third-generation kit opens a model's levels of detail by name, trying each level's compressed file first when the game asks. A skin file can also give the models drawn with a part and the figure's scale. The model kit also reads skeletal models and poses them on the CPU from a legs animation and a torso animation at once, with their tags and levels of detail.
