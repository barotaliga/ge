# menu-settings-rows: questions

The engine's menu model (pages, items, focus, events) gains rows bound to the console: a row shows
a setting's value, writes it back as a console line, runs a command, or shows the keys bound to a
command, and is dimmed while the console lacks what it needs. Any game builds its option pages
from such a table. Questions about the reference's behaviour, which the engine must reproduce
(every lab digest that draws a menu must stay unchanged):

1. What does one row of the table say about itself?
2. Where does a row's value go when changed, and when is it written?
3. When is a row dimmed, and what lights it again?
4. How does each kind of row read its value from the console (toggle, choice, slider, text)?
5. How does each kind of row write its value?
6. How does a row hold some bits of a number?
7. How does a row offer a list of video modes?
8. How does a row show and change the keys bound to a command?
9. How does a typed text setting behave (when read, when written, what is stripped)?
10. How does an action row's console line take words from other rows of its page?
11. What does a tab row do?
12. What does "reset to defaults" do?
13. When are the rows read again from the console?
