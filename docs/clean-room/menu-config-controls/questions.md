# menu-config-controls: questions

Two common pages for the engine's menu, built on its rows bound to the console: loading and saving
a config, and a page of moves showing the keys bound to each and binding a pressed key. A game
supplies its list of moves; the engine owns the pages' behaviour. The reference's behaviour must be
reproduced (every lab digest that draws these pages must stay unchanged):

1. Which files does the load page list, from where, in what order, and how are duplicates treated?
2. What does the load page show with no files, and what are its rows' ids, words and hints?
3. What happens when a file is picked?
4. What does the save page hold, and what happens when the name is entered or SAVE is picked?
5. How is a typed file name cleaned?
6. When are the two pages not offered?
7. What does one move of the controls page say, and how is a page split into tabs?
8. Which keys count as bound to a move, and in what order are they listed?
9. How are a move's keys shown in its row?
10. What happens when a key is bound to a move, and when a move's keys are cleared?
11. When is a move's row dimmed?
12. What belongs to a game or genre rather than the engine here?
