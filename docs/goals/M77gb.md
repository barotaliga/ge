Status: done
Milestone: **A thing in many visibility clusters is sent to every player the original's server sends it to**: a fault of the third generation's kit
Exit: for every brush model of Return to Castle Wolfenstein's eight match maps and Quake III Arena's 36 and every cluster an eye may stand in, `sight_sees` answers as the original's rule does; held by `tests/gen3_sight_test.cpp`
Labs: `se-q3-serve`, `se-rtcw-interop`

Found by comparing the match server with the original's, 2026-12-23: big doors and objective areas
(`mp_base` *28 and *44, `mp_assault` *35, *36 and *71, `mp_village` *6) were left out for some players.

**Built (2026-12-23).** The kit keeps sixteen of a thing's clusters. `sight_sees`
(`kits/gen3/sight.cpp`) sent a thing in more only when it could name one the eye sees; an original
server sends it anyway, but for one case the header states. The last cluster kept is now that of the
last leaf that lies in one, of all the box touches (it was the 128th leaf at most, and none when that leaf
was solid). A box whose far side only touches an axis's plane counts as behind it alone (`q3dm18`: 131
pairs were sent that the original leaves out).

**Checked** with a throwaway program that asked both rules of every brush model where it stands and
every cluster of each map, all areas joined. "Missing" is a model and a cluster where the original
sends and ours did not:

| Map | Pairs | Missing before | Missing now | Sent now, not by the original |
| --- | --- | --- | --- | --- |
| `mp_assault` | 165034 | 4327 | 0 | 0 |
| `mp_base` | 75060 | 2345 | 0 | 0 |
| `mp_beach` | 35986 | 493 | 0 | 0 |
| `mp_castle` | 35046 | 649 | 0 | 0 |
| `mp_depot` | 111720 | 4643 | 0 | 0 |
| `mp_destruction` | 76360 | 2823 | 0 | 0 |
| `mp_sub` | 74703 | 6640 | 0 | 0 |
| `mp_village` | 219988 | 12522 | 0 | 0 |

Quake III Arena, all 36 maps of its packs: 892182 pairs, 71131 missing before on 17 maps (`q3dm11`,
`q3dm12` and `q3ctf3` the most), none now, and none sent that the original leaves out. No lab's digest
moved: their halls are smaller than sixteen clusters.
