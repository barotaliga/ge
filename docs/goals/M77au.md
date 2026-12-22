Status: in progress
Milestone: **A stage that fades by the way its surface faces**: fire on a body is whole on its flanks and gone at its top and underside
Exit: `AlphaFrom::normal_z_fade` is worked out at each vertex in both its forms, against the way the entity's fire rises and by the entity's own alpha, held by a test of the stage's record
Labs: `se-rtcw-world`

**Built (2026-12-22).** The stage was drawn at its peak everywhere, since the record could not tell the
vertex stage what to measure. Two alpha modes of `StageRecord` do now: the peak midway between two
bounds and nothing at them, and, for a bound marked out of reach, half again the entity's alpha less
half of it by the direction. `PlacedMesh::rise` and `ModelOnFrame::rise` say which way up the fade
measures from (the map's own unless a game gives another).

Next: none.
