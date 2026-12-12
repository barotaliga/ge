---
type: Changed
title: Putting text on the clipboard says whether it worked
---

`ge::platform::set_clipboard_text` takes a `std::string_view` and returns whether the text went on the clipboard. With no window (a headless lab or server) it returns false and prints nothing, so a console command can offer to copy a line wherever it runs.
