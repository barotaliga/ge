---
title: A join that fetches from the web is run in the container through the proxy
date: 2026-12-30
scope: .agents/skills/window-recipes/scripts/run.sh
concepts: [connect, sesv, web-proxy, ca-bundle, map-sites]
---

`sesv --root=<install> --base=id1 --port=N --map=dm4 +allow_download 0`, then `run.sh` with
`cl_http_proxy=<host:port, the HTTPS_PROXY one>` and `SSL_CERT_FILE` naming the container's bundle: the
window reaches real map sites. A loose map goes in the data folder (`shooters_edge/data/q1/id1/maps`)
after the first run; the import takes only packs.
