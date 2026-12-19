---
type: Changed
title: Limp bodies get a human skeleton laid over the model
---

A biped's limp body is now built from a skeleton of human anatomy laid over its mesh (`anatomical_rig`, `engine/ragdoll/anatomy.hpp`): a pelvis, a lumbar and a thoracic spine near the back of the trunk, a neck and a skull, hips just above the crotch, knees halfway down, shoulders at the trunk's edge and the arms down to the hands, with a body's masses and ranges. The model's frames then move each joint at most 6% of its height toward where its parts really turn. A game says which way the model faces (`Animation::forward`); a model that does not fit, or whose facing is not given, keeps the rig derived from its frames alone. Ties between parts now go to the longest skin first, up to ten.
