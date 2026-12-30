---
title: What is remembered of an entity by its link count is wrong once its number is used again
date: 2026-12-30
scope: kits/gen3/serve_impl.hpp
concepts: [reach_of, link_count, temp-entity, event, railgun, sight, missing-effect, snapshot]
---

A one-off entity (a rail's line, a blast, a mark) lives a third of a second in a number that is
then given out again, and its link count starts over at 1. A cache keyed by that count answered for
the last entity in the number: 16 of 50 railgun shots on dm6 never reached the player who fired
them, line and mark both, and it came and went with the numbers handed out. Key such a cache by what
it was worked out from too (here the box). To find where an effect is lost, count the same event
at each step: made by the rules, in the snapshot, in the client's effects.
