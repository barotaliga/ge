Status: open
Milestone: **Quake III Arena's maps toured beside the original**, the one game M77de's tool has not been run on
Exit: `original_tour.sh --game=q3` has run on ten maps and its worst views are listed here, each fault with a row
Labs: `se-q3-world`, `se-map-tour`

M77de wrote the command for all four games and had packs for three: no Quake III pack was at hand, so
its line in the script is untried. Set the original up as the `classic-compare` skill says, link the
packs into its `baseq3/`, and run it. If the first map fails, the parts to look at are the console
words that hide the weapon and the things, and the flags given to `se-q3-world`.
