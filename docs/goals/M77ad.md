Status: done
Milestone: **Where a character goes in a fight**: the nearest area to hide in from an enemy and the nearest area to attack one from round a place, searched over the bot map by the route cache's area sight, as kit calls every game on the bot library can use
Exit: `ge::gen3::bot_hiding_area` and `ge::gen3::bot_attack_spot` in `kits/gen3/bot_spots.hpp` with their test
Labs: none new (behaviour held by `tests/gen3_bot_spots_test.cpp`)

**Built (2026-12-21).** Two breadth-first searches over the bot map's ways that skip ladders, shut
areas and the enemy's own. Hiding keeps the best time to each area, passes over ways toward a far
enemy, charges one that comes nearer to it or an area with someone in it, and answers the soonest
area the enemy's area does not see and the game says is hidden (at most 3,000 looked at). The
attack spot walks outward from a place, within a range, through areas the character reaches sooner
than the best so far, and answers one the enemy's area sees and the game can attack from (at most
200). The game hands in its two questions as callbacks and keeps the buffers between calls.

Next: Return to Castle Wolfenstein's characters use them in combat (the campaign's side).
