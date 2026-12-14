---
title: A version 29 map's water may be named for no liquid; its pools' contents say which
date: 2026-12-13
scope: kits/brush/read_v29.cpp, kits/brush/map.hpp
concepts: [liquid, warped-texture, leaf-contents, water-body, dm2]
---

dm2's water is `*04mwat2`, which the name rule calls `other`, so the modern look drew it as a flat
warped face and made no water body. After the leaves are read, every surface marked in a water,
slime or lava leaf whose texture is still `other` takes that liquid. A surface's liquid by name
still wins; `liquid_by_name` itself is unchanged.
