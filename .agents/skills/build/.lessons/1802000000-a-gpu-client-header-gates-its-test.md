---
title: A test is left out of a no-GPU build by the GPU client's own source list, never by a hand regex
date: 2026-12-17
scope: tests/CMakeLists.txt, games/shooters_edge/CMakeLists.txt, .github/workflows/ci.yml, .github/workflows/packaging.yml
concepts: [ge-gpu, no-gpu, webgpu, test-gate, client-gpu, packaging, arm-row]
---

The rows that build without the GPU (`-DGE_GPU=OFF`: the arm test row, the packaging rows) run
only daily and under `full-ci`, so a test whose header reaches `gpu/device.hpp` breaks them a day
after it lands (`shooters_edge_death_view_test` through `client/view/death_view.hpp` and
`client/ragdolls.hpp`). The gate used to be a regex of a few header names; it now reads
`GE_CLIENT_GPU_SOURCES`, the GPU client's files listed with or without the GPU: a test that
includes `<game>/X.hpp` whose `games/<game>/X.cpp` is in it links `<game>_client_gpu` and is built
only when that library is. A new file of the GPU client goes in `se_client_gpu_files` and its test
follows. To check a no-GPU build on a Mac: `cmake -S . -B build/nogpu -G Ninja
-DCMAKE_BUILD_TYPE=Release -DGE_PLATFORM=OFF -DGE_GPU=OFF -DGE_ENCODERS=OFF`, then
`build/nogpu/test-groups.txt` lists the tests that build.
