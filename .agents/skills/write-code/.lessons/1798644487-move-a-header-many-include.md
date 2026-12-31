---
title: A header lifted down a layer leaves its old file as using-declarations when a GPL directory includes it
date: 2026-12-30
scope: engine/cli/ge/json_tree.hpp, engine/core/json_tree.hpp
concepts: [lift, move, include, licence, using-declaration, core]
---

An MPL session may not open a GPL directory's files, so it cannot change their `#include`. When
`cli/json_tree` moved to `core/`, the old header stayed as five lines of `using core::...`; the
next session of the other tier that touches the includer takes it away.
