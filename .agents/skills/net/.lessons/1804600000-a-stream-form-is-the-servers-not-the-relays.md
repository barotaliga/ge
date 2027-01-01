---
title: A relay passes a stream's form on; stage the server's recording settings, not relay versions
date: 2027-01-01
scope: games/shooters_edge/games/q1/net
concepts: [multiview, relay, wide-form, message-128, server-settings, black-box]
---

"Message id N is not known" on a relayed match says what the SERVER wrote. Trying six versions of the
relay found nothing; one server setting (the recording's entity form) gave the same id at the same
offset at once. Read the settings that change the recording first, and rewrite an unknown form at the
door (`qw_wide.hpp`) instead of teaching every reader of it.
