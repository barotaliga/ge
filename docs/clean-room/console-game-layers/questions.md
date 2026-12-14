# console-game-layers: questions

The engine's console (engine/console, which already has setting layers, a layer dropped as a whole,
how a name meets a lower layer's, and scopes) gains the switch between the games one program can
load: each loaded game's own settings in a layer of their own, taken away when another game is
loaded and the new game's put in their place, a config read in the series' shared meanings with the
game's layer out of the way, and a game's longer-lived settings state set aside while another game
is loaded. A program keeps its layer names, what each game registers and what its settings bind to.
Every lab digest and every settings test must stay unchanged.

1. Which layers does the program have, and how is a game's own layer named and recognised?
2. What is the game's scope, and when is it set?
3. What happens when a game's settings are added?
4. What settings does every game share, and when are they added?
5. What is a game module's longer-lived settings state, and what happens to it on a switch?
6. How is another game switched in, and what number comes back?
7. How is a config read in the series' meanings while a game is loaded?
