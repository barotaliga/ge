---
title: Name the moved labs when a merge of main only moves their digests
date: 2026-12-04
scope: tests/digests
concepts: [digests, merge-conflict, affected, rewrite, named-labs]
---

After a merge of main whose only conflicts are lab digests, take main's side and rewrite just
the labs the conflict named: `ge digest <lab> <lab> --write` runs those labs twice and nothing
else. `--affected --write` against a moved main reaches every lab the merged change touches and
ran past an hour in the cloud container for six Quake III server labs; the named run took minutes.
