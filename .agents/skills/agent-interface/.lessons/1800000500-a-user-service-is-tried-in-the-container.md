---
title: A systemd user service can be tried for real in the container, without systemd as process 1
date: 2027-01-01
scope: engine/cli/game/service.cpp, engine/cli/game/service_plan.cpp, tests/gamecli_service_test.cpp
concepts: [service, systemd, cgroup, linger, reboot, container]
---

`systemd --user` ends with code 1 and no word when it cannot make its own cgroup. As root: make a
user, `/run/user/<uid>` of its own (mode 700) and an empty `/run/systemd/system` (systemctl looks
for it), then a folder `t` under both `/sys/fs/cgroup/systemd` and `/sys/fs/cgroup/unified`, owned by
that user; write the shell's pid into both `cgroup.procs` and start `/lib/systemd/systemd --user` as
the user with `XDG_RUNTIME_DIR` and `DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/<uid>/bus`.
`systemctl --user` and the CLI's `service` then work whole. Ending that systemd and starting it
again is the reboot. The programs must be copied where that user can read them.
