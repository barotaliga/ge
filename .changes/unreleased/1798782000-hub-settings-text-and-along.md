---
type: Added
title: "The hub's settings: a box for a pasted code, and rows that move together"
---

A game's hub can name a text row (`HubSetting::Kind::text`), whose pasted line goes last in the
visitor's config, and lines a row writes along with its own
(`HubSetting::along`), so two settings that mean one thing never say different things.
