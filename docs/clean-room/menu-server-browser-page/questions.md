# menu-server-browser-page: questions

The engine already has the server list (queries, masters, LAN, filter, sort, view), the
rendezvous directory, web fetches and the forwarders' route finder. This adds the page around them
that lets any multiplayer game's menu find servers and join one, drawn in the engine's modern menu
look. The reference's behaviour and drawing must be reproduced exactly (lab digests of the page must
stay unchanged):

1. What does a game hand the page, and what can it override?
2. Which settings does the page keep, with what defaults, ranges, help and related settings?
3. Which console commands does it add?
4. What happens when the page opens?
5. What are one open's sources in place of the configured ones?
6. How are lists of servers on the web read?
7. What does a refresh do?
8. What happens each frame?
9. Which files are kept between sessions, and when are they read and written?
10. What runs when a refresh is over?
11. How are the rows built from the list?
12. How does the sort work: its codes, LEFT and RIGHT, D, and the words for it?
13. How do a game's own sort and pacing settings replace the page's?
14. What do the filter keys do, and how are the filters worded?
15. How do the keys, the pointer and a look's buttons work?
16. What happens on a join?
17. How are routes through forwarders found and shown?
18. When is a row coloured?
19. What are the page's fixed words?
20. How are the sizes worked out, and how is the title row drawn?
21. Which columns are there, how wide, and which go first on a narrow screen?
22. How is the footer drawn?
23. How are the rows drawn and scrolled, what do the empty states show, and what is a problem?
24. How does a game that draws its own look use the page?
25. How is a server's text made printable, and how are words split and cut?
