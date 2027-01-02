Status: open
Milestone: **The campaign bot on Final Doom**: TNT and Plutonia
Exit: `campaign-play --as=doom` plays all 64 levels at the middle skill from three chances each; every level ends at its exit or is reported with the place and the reason, and none is excused beforehand
Labs: `campaign-play`
Priority: 25
Phase: 1.5

Asked for by the owner on 2027-01-02. Goes on from M61an with the same bot. Its items are the row marked `M61ao` in
`porting/shooters-edge/doom-ledger-shared.md` (1 missing on 2027-01-02).

TNT's MAP31 is played with its yellow key mended (`sv_mapfix`, M61ac), so it needs no exception. One run with the
setting off is the proof of the report: it must name the yellow key as what shuts off the rest.

- **Written in:** the lab's Doom file and the module; the thread works under GPL-2.0-or-later.
- **Starts after:** M61an, M61ac.
- **Can run beside:** M61ad, M61ae.
