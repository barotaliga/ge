---
title: Headless, a drawn page's frames must wait for the GPU, or Chromium loses it
date: 2026-12-30
scope: engine/web
concepts: [web-viewer, headless, chromium, webgpu, swiftshader, hub, finer-files]
---

- On a software adapter a page queues frames faster than they are drawn, and after about 30 s the
  browser's GPU process dies. Wrap `requestAnimationFrame` in the test script so each frame waits
  for `device.queue.onSubmittedWorkDone()`. The first picture still takes about 4 minutes.
- What a page fetches while it plays (`web::Finer`) moves on once a frame, so such a run fetches
  almost nothing. To test the fetch, run without the wait and count the requests; for a picture
  with the finer files, do that first in a kept browser profile and take the picture from it.
