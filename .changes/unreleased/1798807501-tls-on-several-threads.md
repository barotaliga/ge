---
type: Fixed
title: Secure downloads that run at the same time no longer fail or leak
---

Several https connections at once, as when DEMOS asks its sites, could fail with a certificate error that was not one. Each now has the TLS library to itself while it works.
