---
type: Added
title: NVIDIA Reflex on the native presenter
---

The Vulkan side path's presenter can run in NVIDIA Reflex's low-latency mode where the driver has it: the driver paces the frames, the game marks each frame's moments, and the present is marked with its frame's id. Without Reflex every call does nothing.
