# End-of-match statistics of a competitive QuakeWorld server mod: answers

"The reference" is the server mod's public source. Each fact is marked read (read in the source), derived (follows from facts read) or open. Nothing was measured: the program was not run. A name a player, a demo reader or a server owner sees stands in double quotes on a line marked (seen) for a file or stream, or (printed) for the console.

Weapons are axe, shotgun (SG), super shotgun (SSG), nailgun (NG), super nailgun (SNG), grenade launcher (GL), rocket launcher (RL) and lightning gun (LG). Armours are green (GA), yellow (YA) and red (RA). "The mode is a team mode" means team play or capture the flag (CTF).

## 1

What is given, for whom, and where it ends up.

### Where the numbers go

- Three outlets exist: text on every console, a statistics file beside the server's demo, and the same file placed inside the demo stream. (read)
- The console text is shown once at the end of a match, in this order: one block per player, the team summary (team modes), the top lists (every mode but duel), the team scores, and a note that explains the mark on players who had left. (read)
- The file is written only when the server is recording a demo, knows its own address, and its demo text setting has the value for "statistics": "sv_demotxt" at 2. (seen) (read)
- The JSON form is always written then. An XML form is written beside it when the server's format setting, "k_demotxt_format", asks for it, and XML is that setting's default. (seen) (read)
- The JSON file is also placed in the .mvd and in the live broadcast as hidden data, when the server program can carry hidden messages. Without that ability the .mvd holds no end-of-match statistics. (read)
- If the server owner has set a web address for statistics, the JSON file is posted there too. (read)
- A match that is broken off still gives its statistics, but its demo is deleted when it had run for less than a set time (2 minutes unless the server says otherwise) and has no match tag. (read)
- Round-based duel matches give their statistics once, when the whole match is over and not after each round. Clan arena prints its own tables and does not write the file through this path. (read)

### What an .mvd carries besides the final file

- One hidden message per damage event, whenever the server program can carry them: cause of damage, a splash mark, attacker's number, victim's number, amount. The amount is armour absorbed plus the health the hit would have taken, not capped by the victim's health, and held between 0 and 9999. (read)
- That amount therefore differs from the totals in the final file, which are capped (see 2). A reader who sums the stream gets a higher "given" than the file states. (derived)
- Running shots and hits per player and weapon, sent as a console comment line each time they change: "//wps", then the player's slot, the weapon's short name, attacks, hits. (seen) (read)
- Console comment lines that start with the mod's own name and then a word: "took" (item entity, seconds until it returns, player), "timer" (item entity, seconds, for the megahealth), "drop" (pack entity, weapon, player), "bp" (pack entity, player who took it), "expire" (a pack that vanished) and "matchstart". (seen) (read)
- "drop" and "bp" are sent only for packs that hold an RL or an LG. (seen) (read)
- A separate XML event log can be written during the match, not into the demo. It has every damage (time, attacker, victim, cause, quad or not, splash or not, amount, armour part or health part), every death (the same, plus armour left, height, seconds lived), every item picked up, and packs and powerups dropped and taken. (read)

### The match, in the JSON file

- "version" (3), "date" (server's local time with zone), "map", "hostname", "ip", "port", "matchtag" (free text set for a tournament game). (seen) (read)
- "mode": one of duel, team, ctf, ffa, clan-arena, rocket-arena, midair, instagib, hoonymode, race, unknown. (seen) (read)
- "tl" (time limit, minutes), "fl" (meant as the frag limit), "dm" (deathmatch rule number), "tp" (teamplay rule number). (seen) (read)
- "fl" in the JSON file holds the time limit again, by mistake. The XML form holds the right frag limit. Do not trust it when importing. (seen) (read)
- "duration": seconds since the match started, overtime included. "demo": the demo's file name. (seen) (read)
- "teams": a list of team names and nothing more. "players": one entry per player, players who left included, grouped team by team. (seen) (read)

### Each player, in the JSON file

- "name", "team", "login" (account name, empty when none), "top-color", "bottom-color", "ping". (seen) (read)
- "ping" is the one value the server holds for the client when the match ends. It is not an average, a minimum or a maximum. (seen) (read)
- For a player who has left, colours, ping and login are not available in this place and are likely empty or 0. (derived)
- "stats": "frags", "deaths", "tk" (team kills), "spawn-frags", "kills", "suicides". (seen) (read)
- "dmg": "taken", "given", "team", "self", "team-weapons", "enemy-weapons", "taken-to-die". (seen) (read)
- "taken-to-die" is damage taken divided by deaths, and 99999 for a player who never died. (seen) (read)
- "xferRL" and "xferLG": packs with that weapon handed to the team. (seen) (read)
- "spree": "max" and "quad". "control": seconds, duel only. "speed": "max" and "avg", map units a second. (seen) (read)
- "handicap": only when it is not 100 percent. "bot": "skill" and "customised", only for a bot. (seen) (read)
- "weapons": an entry per weapon named "axe", "sg", "ssg", "ng", "sng", "gl", "rl", "lg", left out when the player neither fired it, died to it, dropped it nor took it. (seen) (read)
- In a weapon, "acc": "attacks", "hits", and for GL and RL also "real" and "virtual". (seen) (read)
- In a weapon, "kills": "total" (enemies killed with it), "team" (team mates killed with it), "self", and "enemy". (seen) (read)
- "enemy" there does not mean kills with that weapon. It is how many enemies died while carrying it, whatever killed them. It is 0 for axe and SG, in deathmatch 4 and up, and in instagib. (seen) (read)
- In a weapon, "deaths": how often enemies killed this player with it. "damage": "enemy" and "team". (seen) (read)
- In a weapon, "pickups": "dropped", "taken", "total-taken", "spawn-taken", "spawn-total-taken". (seen) (read)
- "deaths" and "pickups" are left out in deathmatch 4 and up, where everybody spawns with everything. (seen) (read)
- "items": "health_15", "health_25", "health_100", "ga", "ya", "ra", "q" (quad), "p" (pentagram), "r" (ring). Each has "took" and, when at least one second, "time". (seen) (read)
- CTF adds "ctf": "points", "caps", "defends", "carrier-defends", "carrier-frags", "pickups", "returns", and "runes" with seconds held for each of the four runes. (seen) (read)
- Midair adds "midair": "stomps", counts for bronze, silver, gold and platinum hits, "total", "bonus", and "heights" with total, max and average. (seen) (read)
- Midair ranks by how high the victim is above the spot where the rocket was fired: up to 256 units bronze, up to 512 silver, up to 1024 gold, above that platinum. They give 1, 2, 4 and 8 frags. (read)
- Instagib adds "instagib" with airborne kills, heights, rings, stomps and multi-kills. Rocket arena adds "ra" with wins and losses. An LG practice mode adds "lgc" with hits and misses by distance. Round duels add each round's result and frags. (seen) (read)
- How long each weapon was held is counted but is not in the file. (read)
- Race replaces the players list with a "race" block: route, rules, pacemaker and one entry per racer. (seen) (read)

### Only on the console, for each player

- Rank, printed in brackets after the frags: it is frags minus deaths, not a place in the list. (printed) (read)
- Efficiency in percent: frags divided by frags plus deaths, 0 for a player without a positive score. CTF leaves the flag points out of the frags first. Rocket arena uses wins and losses. (printed) (read)
- Accuracy in percent: LG, SG and SSG as hits by attacks, and RL and GL by their "virtual" hits. (printed) (read)
- "RL skill": the average would-be damage of a rocket that counted as a virtual hit, and the number of direct hits. (printed) (read)
- "Time": control in seconds and percent of the match in duel, quad time in the other modes. (printed) (read)
- "EndGame" and "OverTime", duel only: health and armour with its colour at the final whistle, and when overtime began. (printed) (read)
- After the match a player can ask for the last statistics again as tables with "/laststats". Those also show how long each item and each weapon was held. (printed) (read)
- Movement checks on key presses (how regular the strafing is, opposite keys overlapping). (printed) (read)
- None of these are in the file, but rank, efficiency, accuracy, average damage per death and percentages can be worked out from it. The average rocket damage, the overtime and end stacks and the movement figures cannot. (derived)

### Each team

- Every team total is a sum over the team's players, players who left included. A player without a team name is left out. (read)
- On the console: LG, SG and SSG accuracy, direct hits with GL and RL, armours and megahealths, powerups, RL and LG taken, killed, dropped and handed over, damage taken, given, to enemies carrying RL or LG, and to the team, quad time, and in CTF the flag counts and share of time with each rune. (printed) (read)
- "Team scores": the frags of the players present, the frags of those who left shown apart, the total, and the share of all frags in percent. (printed) (read)
- The JSON file has no team totals at all. They must be summed from the players. (derived)
- The XML form does have a team block: frags with those of departed players, deaths, team kills, damage taken, given and to the team, and the weapon and item counts. (read)

### The match's top lists

- Every mode but duel: most "Frags", "Deaths", "Friendkills", best "Efficiency", longest "FragStreak" and "QuadRun", most damage given ("Annihilator"), most damage taken per death ("Survivor"), and in CTF most "Captures" and "FlagDefends". (printed) (read)
- Deathmatch 1 adds the most enemy RL carriers killed ("RL Killer") and the best SG accuracy ("Boomsticker"). (printed) (read)
- These lists are console only, and all of them can be worked out from the players in the file. (derived)

## 2

What each number counts.

### Shots and hits

- Counting is by contact, not by damage. A hit counts whether the target is an enemy or a team mate, and also when the target takes no damage (pentagram, teamplay rule). A hit on a door or a button never counts. (read)
- Axe: each swing is one attack, each swing that reaches a player is one hit. (read)
- SG: every pellet is an attack, 6 a shot, and every pellet that strikes a player is a hit. (read)
- SSG: the same with 14 pellets a shot. Fired with a single shell left, the shot is an SG shot and counts there. (read)
- A variant rule set fires 21 pellets from the SSG, and instagib counts the whole shot as one attack. (read)
- NG and SNG: every nail is an attack, every nail that strikes a player is a hit. (read)
- LG: every cell's worth of beam (ten a second) is an attack, and it is a hit when that beam strikes a player. (read)
- An LG discharge in water is neither an attack nor a hit, although its kills and damage are credited to the LG. (read)
- GL and RL: every launch is one attack. "hits" are direct hits only: the projectile itself touched a player who is not its owner. Splash never adds to it. (seen) (read)
- GL and RL "real" hits: every other player who lost health or armour to the explosion or the direct hit, team mates included, the shooter excluded. (seen) (read)
- GL and RL "virtual" hits: the same, but it also counts a player whose health was spared by pentagram, god mode or a teamplay rule. (seen) (read)
- One rocket that hurts three players adds three real and three virtual hits, so these two can exceed the attacks. (derived)

### Kills, deaths and frags

- Deaths: every death of the player, whatever the cause. (read)
- Team kill: in a team mode only, killing another player with the same, non-empty team name. It adds to the killer's team kills and never to kills. (read)
- Suicide: only a death the player caused, such as their own rocket, own discharge or the kill command. (read)
- A death by the world (lava, slime, drowning, falling, a trap) is a death and costs a frag, but it is not added to the player's suicides. (read)
- Kill: any other death caused by a player. In a mode without teams, or for players with no team name, everybody is an enemy. (read)
- Deaths therefore equal kills suffered plus team kills suffered plus suicides plus world deaths, and the last group is the remainder that no field states. (derived)
- Frags are the score, not the kills. A kill gives 1, a team kill takes 1, a suicide takes 1, the kill command takes 2, a world death takes 1. (read)
- A telefrag of a team mate costs nothing unless the server says so. Telefragging someone who has the pentagram kills the one who arrives and takes 1 frag from them. (read)
- In that pentagram case, and when two pentagram holders telefrag, the killer gets a kill but no frag. (read)
- CTF adds its bonuses for flags and defence to the frags. "points" holds that part alone. (seen) (read)
- Midair, the LG practice mode and the rule that pays frags for damage give no frag for a plain kill, but the kill is still counted. (read)
- Spawn kill: an enemy kill within 2 seconds of the victim's spawn. Team kills and suicides never count. (read)
- Per weapon, a kill goes to what did the killing, not to what was in hand. Stomps, telefrags and the like go to no weapon and so are missing from the weapon list. (read)
- The sum of kills over the weapons can be lower than the player's kills. (derived)

### Damage

- One hit's damage is the armour it removed plus the health it removed. The health part is capped at the health the victim had left, so overkill is not counted. (read)
- Quad and runes are in the number, since it is taken after them. (read)
- When pentagram, god mode or a teamplay rule saves the victim's health, only the armour that was lost counts. With the teamplay rule that spares armour too, nothing counts. (read)
- When the server pays frags for damage, two things change: damage against a pentagram counts in full and uncapped, and a telefrag counts as 0. (read)
- "given" and "taken": only between a player and another player who is not a team mate. One player's hit adds the same amount to both sides. (seen) (read)
- "taken" leaves out damage from team mates, from oneself and from the world. "taken-to-die" inherits that. (seen) (read)
- Over a whole match with everybody's record kept, the sum of all "given" equals the sum of all "taken". Only hits where both sides are players are counted at all. (seen) (derived)
- "team": damage to team mates when a teamplay rule is on. It depends on the teamplay number and not on the mode's name, unlike team kills. (seen) (read)
- "self": all damage a player did to themselves, with the same cap. (seen) (read)
- "enemy-weapons": the part of "given" that landed on somebody who had an RL or an LG in the inventory at that moment, in hand or not. "team-weapons": the same for "team". (seen) (read)
- Per weapon, "damage" splits "given" and "team" by what did the damage. Discharge goes to the LG. Stomps, telefrags and other causes are in the totals only. (seen) (read)

### Items

- "took" goes up when the item is really taken. Touching a health box at full health or a weaker armour takes nothing and counts nothing. (seen) (read)
- Health boxes are counted by size: 15, 25, and the megahealth as 100. The healing itself is not summed. (read)
- Armour time runs from the pickup until another armour is taken, the player dies, or the match ends. (read)
- Armour that is shot away completely does not stop the clock, so the time is "time since pickup and still alive" and not "time with armour on". (derived)
- Taking the same colour again adds the time so far and starts over, so no time is counted twice. (read)
- Powerup time runs from pickup until it runs out, the player dies, or the match ends. A quad dropped by a dead player and taken by another counts as a pickup for the other. (read)
- The megahealth has a count but its time is never started, so no time is given for it. (read)
- Powerups can also be given by a mode at spawn. Those are not pickups. (derived)

### Weapons taken, dropped and handed over

- "total-taken": every weapon picked up, from the map or a pack, even one the player had. (seen) (read)
- "taken": only those the player did not have at that moment. (seen) (read)
- "spawn-total-taken" and "spawn-taken": the same two, but only from the weapon's place on the map and never from a pack. (seen) (read)
- What came from packs is the difference between the pairs. (derived)
- "dropped": packs left at death with that weapon in them. By default it is the weapon in hand, and server rules can make it the best weapon with ammunition or the last one fired. (seen) (read)
- Nothing is dropped after the kill command, when packs are switched off, or outside a running match. (read)
- "Killed" on the console for RL and LG is the number of enemies who died carrying it, the same number as "enemy" in the file. (printed) (read)
- A hand-over needs a team play mode. It is credited to the one who dropped the pack when someone with the same team name takes it and it holds an RL (or an LG). It does not matter if the taker already had one. (read)
- The hand-over does not test that the taker is somebody else, so a player who respawns and takes their own pack also gets the credit. (derived)
- The dropper is found by name among the players present, so nothing is credited if they have left or changed name. (read)
- There is no way to hand over a weapon other than a pack left at death. (derived)

### Sprees, control and speed

- "max" is the most kills in a row without dying. An unfinished one counts at the end of the match. Killing a team mate does not add when teamplay is on. (seen) (read)
- With teamplay off, one's own suicide adds one to the spree just before it ends, so such a spree can read one too high. (derived)
- "quad" is the most kills during one quad. It starts from 0 at each quad pickup and at death. (seen) (read)
- Control exists in duel only. It begins when a kill makes the player's running spree 2 or more, and ends when they die or the match ends. It says nothing about items or armour. (read)
- Speed is horizontal only: sideways and forward, not up and down. It is sampled every frame of the player while the match runs. (read)
- The average is over the player's own frames, so time spent dead or standing still pulls it down, and it is weighted by frames and not by time. (derived)
- No ping history, packet loss or frame rate is kept. (read)

### Worth deciding for our own standard

- State both capped and uncapped damage, since the final file and the stream disagree. (derived)
- Give world deaths a field of their own, and say whether they are suicides. (derived)
- Call "enemies killed while carrying this weapon" by a name that says so. (derived)
- Keep direct hits and splash hits apart for GL and RL, and hits on enemies apart from hits on team mates, which the reference never separates. (derived)

## 3

When counting starts and stops, and players who come and go.

### Start

- Warmup is not counted in any final number. When the countdown ends, every player's counters, frags, kills, deaths, team kills and suicides go back to 0, and everybody is spawned again. A handicap is kept. (read)
- Shots, hits and damage do run during warmup, and the demo or the viewer may see them, but the reset removes them. (read)
- Kills, deaths, speed and item pickups are counted only while the match runs. (read)
- During the countdown weapons cannot fire. (read)
- In a round-based duel the counters are kept from round to round and are reset only at the first. Clan arena counts only while its round is being fought. (read)
- "duration" and all times start from the end of the countdown. (seen) (derived)

### Overtime

- Overtime goes on with the same counters. Nothing is reset or kept apart, so the final numbers cover normal time plus overtime. (read)
- The one thing noted when overtime begins is each player's health and armour, shown in duel. (read)
- Overtime can be extra minutes, sudden death, a two-frag lead, or a golden frag. It comes when the leaders are level, and the two-frag form also with a difference of one. The file does not say that it happened. (read)
- It can be inferred when "duration" is longer than the time limit. (seen) (derived)

### End

- At the final whistle powerups are taken away, all running times are closed, unfinished sprees are compared with the best, and then the statistics are given. (read)
- Nothing that happens after the whistle reaches the statistics, since they are given at the whistle. (derived)

### Leaving

- A player who leaves during the match stays in the statistics. Their counters, frags, kills, deaths, team kills, suicides, name, team and colours are kept, with running times closed at that moment. (read)
- An unfinished spree is not closed at that moment. It is kept as running, and the best spree so far is what the file shows if they never return. (derived)
- They appear among the players in the file with no mark that they left. The console does mark them. (read)
- They are not kept when the server allows anybody to join a running match, or in the mode without a match start. Then their numbers are gone. (read)
- Becoming a spectator is leaving: it goes through a new connection. (derived)

### Coming back

- They are recognised by name alone, and in team modes the team must be the same, else they are refused. (read)
- All counters, frags, deaths and team kills go on from where they were, and the kept record is removed, so nothing is counted twice. (read)
- Kills and suicides are not restored: only the frags, deaths and team kills are, together with the detailed counters. After a return the player's "kills" and "suicides" count from the return only. This looks like an oversight. (seen) (read)
- The kills by weapon are complete, so their sum shows the gap. (derived)
- Time away is in no counter. The running spree also goes on, as if the player had not left. (derived)
- Somebody who returns under another name is a new player with new numbers, and the old record stays in the file beside it. (derived)
- A newcomer during the match starts from 0 when the server lets them in. Usually that takes a team already in the match with a free place. (read)

### Changing team

- A team change is refused from the start of the countdown to the end of the match, so one player's numbers always belong to one team. (read)
- Clan arena lets approved late players join a team, and a player who returns to another team there does not get the old numbers back. (read)
- A new name during the match is not followed by a kept record made under the old one. How the demo shows the change is open. (open)
