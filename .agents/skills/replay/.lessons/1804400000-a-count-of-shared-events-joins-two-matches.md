---
title: A count of shared events joins two different matches, so ask for the share and follow the clock
date: 2027-01-01
scope: engine/replay/sync_events.hpp
concepts: [sync, merge, events, uneven-clock, bends, different-match, minute-calls]
---

Every match on a map has the same countdown and minute calls: two different matches agreed on 80 to 140
events at one offset and on 40 at the next, which a vote takes for a sure win. Of all that both views had
to see it is a sixth at most, and 0.87 and more within one match. Before calling an offset ambiguous, print
offset against time for the events each view shows once (`secli demos timeline <demo> --json`): a slowly
bending line is one recording's uneven clock (up to 4 parts in a hundred at a time in `.qwd` files), and a
"rival" offset is then the same match a few minutes later. Go between clocks by `to_timeline` and `to_local`
only: where a view has bends, its offset and drift are no more than close.
