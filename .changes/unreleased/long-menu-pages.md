---
type: Changed
title: A menu page too long for the screen scrolls instead of shrinking its letters away
---

`ui::layout_menu` shrinks a page no further than its words still read; a longer one keeps readable
words and shows the rows round the focus, with an arrow at each end that has more (a click on it brings the
next rows). `MenuLayout::items` stays index for index with the page's items; a row out of sight has
an empty box, which a view of your own must skip.
