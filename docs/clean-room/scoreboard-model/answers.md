# scoreboard-model: answers

## 1
One row is one player, kept in the order of the server's slots: the player's name (text), score
(a whole number, may be negative), ping (whole milliseconds), packet loss (whole percent, 0 to
100), minutes on the server (whole minutes), the player's team (text, may be empty), whether the
player is a spectator, and whether the row is the local player. (read)
A game may keep more per player beside the row (for a shooter, the player's two colours); the
model never reads them. (derived)

## 2
The rows in slot order, whether the match is played in teams, and the map's clock as whole minutes
and seconds (for the strip that shows the clock under the board). (read)

## 3
Every row is listed once. Players are ordered by score, the highest first. Rows of equal score keep
their slot order (the order is stable). A spectator is ordered as though their score were -999, so
spectators come after every player whose score is above -999, in slot order among themselves; a
player whose score is -999 ties with the spectators and keeps slot order with them, and a player
below -999 comes after them. The result is a list of slot positions, not copies of rows. (read)

## 4
One team's summary: the team's name, the sum of its players' scores, the number of its players,
its players' lowest ping, their mean ping and their highest ping (whole milliseconds), and whether
it is the local player's team. The mean is the sum of the pings divided by the number of players,
the fraction dropped (whole-number division). Before any player is counted the lowest and the mean
read 999 and the highest 0; a team always has at least one player once listed, so the 999 shows
only as the starting value. (read)

## 5
A row counts toward a team when it is not a spectator, its name is not empty and its team is not
empty. The team's name is the row's team cut to its first 16 characters (bytes); two rows are on
the same team when those cut names are equal, exactly (case matters). A team is first listed where
its first counted row appears in slot order. (read)

## 6
Teams start in the order they were first listed (5). Then, for each place from the first to the
last, the teams after it are visited in their current order, and whenever the visited team's
score sum is strictly greater than that of the team now in the place, the two trade places. Equal
sums never trade. The result can put two teams of equal sums in a different order than they were
first listed (a swap that moves a higher team up can carry an equal one past another); the digests
depend on reproducing exactly this order. (read, derived)

## 7
The local player's team is the cut team name (16 characters) of the row marked local, when that
row is not a spectator; when the local row is a spectator or no row is local, no team is marked.
Each team whose cut name equals it is marked, whether or not the local row itself counted
toward the teams (an empty local name still marks its team). (read)

## 8
One flag: whether the board has gone to its compact spacing because the rows ran past the space
the game gives them. Once set it stays set for the rest of the board's life (it does not go back
when players leave). The game sets it while drawing; the model only keeps it. (read)

## 9
Stays out of the engine: what a score is called and which columns a genre shows (frags, deaths,
the kill feed's words: the shooter genre's); a player's colours and how they map into a palette
(each game's: in one game, a colour 0 to 15 is clamped to 0 to 13 and fills with the palette
entry sixteen times it plus eight); every drawing of the board, its pictures, letters, spacing
and the clock strip (each game's, and the shell's own modern board). (read)
