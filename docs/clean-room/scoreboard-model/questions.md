# scoreboard-model: questions

The engine (MPL) gains a scoreboard model every game can use: the rows a match's board lists,
their order, and the teams' summary. A game draws the board itself; the engine owns only the
model. Questions about the reference's behaviour, which the engine's model must reproduce exactly
(every lab digest that draws a board must stay unchanged):

1. What does one player's row hold, with units and ranges?
2. What does the whole board hold besides the rows?
3. In what order are the rows listed? How are ties, spectators and extreme scores ordered?
4. What does one team's summary hold, and how is each field worked out?
5. Which players count toward the teams, and how are team names compared?
6. In what order are the teams listed, including ties?
7. Which team is marked as the local player's?
8. What state does the board keep from one frame to the next?
9. What belongs to a game or a genre rather than to every game (so it stays out of the engine)?
