# replay-player-table: questions

The engine's replays (engine/replay) gain the players' table a viewer of a recording of every
player can show (one row a player, laid out by a template the player sets), and picking the player
to follow by a part of a name. Each game keeps the values its codes print (health, weapons, places)
and its settings' names and default template; the engine gives the template reader, the header
row and the name search. Every lab digest that shows the table must stay unchanged.

1. What does a row template look like, and which codes does it know?
2. How is a template filled: widths, alignment, unknown codes and a code at the very end?
3. What is the header row, and how does it relate to the player rows?
4. Which players get a row, in what order, and when is there no table at all?
5. How is a player's name made plain for the search?
6. How is the player to follow found from the wanted text?
