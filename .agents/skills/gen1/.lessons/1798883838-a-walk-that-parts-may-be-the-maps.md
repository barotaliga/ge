---
title: A walk that parts from the original may be the map's doing, not the move's
date: 2027-01-02
scope: kits/gen1, tests/golden/gen1_course.txt
concepts: [compare, trace, recording, moving-rooms]
---

Comparing a body's tics with the original's over a whole map, three walks of 27 parted hundreds of tics in. All
three had walked over a line that lowers a lift or a floor: the move was right and the room was not moved. Look at
which lines with a kind were crossed before the first tic that differs (`LevelHooks::crossed`) before reading the
move again. For a check of the move alone, take a map where no line has a kind, such as the one in the golden.
