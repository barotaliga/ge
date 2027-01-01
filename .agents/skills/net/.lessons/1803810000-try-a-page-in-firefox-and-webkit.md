---
title: A hub page is tried in Firefox and in Safari's engine here, with the keys a visitor presses
date: 2027-01-01
scope: engine/hub
concepts: [hub, firefox, webkit, safari, webdriver, selenium, controls, radio, accessibility]
---

The container has Chromium alone, but `apt-get install webkit2gtk-driver` (WebKitWebDriver and a
MiniBrowser, under `xvfb-run`), Mozilla's Linux archive with geckodriver, and `pip install selenium`
run one script of real key presses and clicks in both other engines. Compare the config it leaves in
`localStorage`, not only the pictures: that is how two windows' radio buttons of one name, which are
one group over the whole page, were found to unmark each other.
