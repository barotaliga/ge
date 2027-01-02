Status: open
Milestone: **The campaign bot on Doom II**
Exit: `campaign-play --as=doom2` plays Doom II's 32 levels at the middle skill from three chances each, both secret levels too; every level ends at its exit or is reported with the place and the reason
Labs: `campaign-play`
Priority: 25
Phase: 1.5

Asked for by the owner on 2027-01-02. Goes on from M61am with the same bot. Its items are the rows marked `M61an` in
`porting/shooters-edge/doom-ledger-shared.md` (2 missing on 2027-01-02).

New to the bot: levels opened by deaths (MAP07), a last level that ends when shots reach what hides behind a wall
(MAP30), the secret exits of MAP15 and MAP31, the super shotgun, and the monsters that raise the dead or fire
from far away.

- **Written in:** the lab's file for the two games, kits/gen1 and games/shooters_edge/games/doom2; kits/shooterbots for what every game gains; the thread works under GPL-2.0-or-later.
- **Starts after:** M61am, M61z.
- **Can run beside:** M61v, M61w, M61ac, M61ad.
