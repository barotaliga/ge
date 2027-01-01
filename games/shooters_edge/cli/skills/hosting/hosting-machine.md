---
name: hosting-machine
part-of: hosting
description: "The machine under a server: getting the programs, a rented machine, opening a port at home or there, running again after a reboot, updating."
---

# The machine

## The programs

| Program | What it is | A port |
| --- | --- | --- |
| `sesv` | The server, every game | UDP |
| `setv` | The TV | UDP, and TCP for browsers |
| `sefwd` | The forwarder | UDP, and TCP for browsers |
| `seproxy` | The proxy | UDP |
| `sehub` | The hub | TCP |
| `secli` | This one, which starts and asks the others | none |
| `sebot` | The bots | none |

They lie in one folder (`secli path cli`), and only those that lie there can be started. None needs a screen or a
graphics card, and a server of 16 players runs on the smallest machine one can rent.

Missing ones are built from the source, on the machine itself or on another with the same system and processor:

```sh
git clone https://github.com/barotaliga/ge && cd ge
sudo tools/setup-ubuntu.sh                       # tools/setup-macos.sh on a Mac, tools\setup-windows.ps1 on Windows
make install:server install:cli                  # and install:tv, install:forward, install:proxy, install:hub
```

The commands land in `~/.local/bin`. The build takes 4 GB of memory and up to an hour on a small machine: on a rented one
with less, build elsewhere with the same Linux release and copy the programs over with `scp`.

## At home

The router keeps the internet out until the port is forwarded to this machine. Say what you are about to do: "I'll ask your router to
let game traffic on UDP port 27500 through to this machine. Nothing else is opened, and it closes when the server stops." With their yes:

```sh
secli host stop 27500                                             # when it runs already: it is asked at the start
secli host --dedicated --fs_basegame=q1 --map=dm4 --open-port
```

The answer is the router's own. "The router forwards UDP 27500": the address in that line is the one to give friends; keep it for good with
`secli server set sv_open_port 1`. When no router answered, the user does it on the router's own page (usually at the address `ip route` or `route -n get default`
names as the default): forward UDP 27500 to this machine's address, and give the machine a fixed address there, or the
forward points at nothing in a week.

**No forward will help** when the router itself has no public address: the one on its status page starts with `100.64` to `100.127`, `10.`, `192.168.` or
`172.16` to `172.31`. The home connection's provider shares one address among many. Then: ask the provider for a public address, rent a small machine,
or list the game at a rendezvous someone runs (`--listed=<host:port>`, a hub can be one), which brings players in through it.

The machine's own firewall:

| System | Let it in |
| --- | --- |
| Linux with ufw | `sudo ufw allow 27500/udp` (only when `sudo ufw status` says active) |
| Linux with firewalld | `sudo firewall-cmd --permanent --add-port=27500/udp && sudo firewall-cmd --reload` |
| macOS | It asks once when the server starts: Allow |
| Windows | It asks once when the server starts; else `netsh advfirewall firewall add rule name="sesv" dir=in action=allow protocol=UDP localport=27500` as administrator |

A home address changes now and then. For a server that stays, a free dynamic name service gives it a name.

## A rented machine

Any small Linux machine near the players does; distance is the one thing money does not fix later. Then, with the user's yes for each:

1. **A user of its own**, not root: `sudo adduser --disabled-password games`, and everything below as that user.
2. **Two firewalls.** The machine's own (the table above) AND the provider's, on its web page ("security group", "network"): the same
   ports there. A server nobody reaches though it answers locally is nearly always this one.
   Never turn ufw on before its rule for ssh (`sudo ufw allow OpenSSH`): it would shut the user out.
3. **The game's files** go over with `rsync -av <folder> games@<machine>:`, from the user's own copy. Keep them out of any folder a web server shows.
4. The public address is the one they ssh to.

## After a reboot

`secli host` ends with the machine. `secli service` keeps any of the programs running, and starts it again when it falls over or the machine
restarts. Say that it changes what starts with the machine; then:

```sh
secli host stop 27500
secli service add qw --fs_basegame=q1 -- sesv --map=dm4         # the game before the --, as for every secli command
secli service list
```

`--dry-run` shows the file it would write and the commands. The same for the others: `secli service add tv -- setv ...`. `service stop`, `start`, `restart` and
`remove` take the name, `secli logs qw` reads its log. A command in the answer that needs the user's
password (`loginctl enable-linger`, anything with `sudo`) is theirs to run: give them the line. A password among the program's words is refused: it belongs in
`server.cfg`. A program that reads a file from the folder it starts in gets `--folder=<that folder>` before the `--`.

Prove it: after the next restart, or `service stop` and `start`, `secli server info` answers.

## Update

Everything that talks to each other is updated together: server, TV, forwarder and hub from the same build. Read nothing into a fault between an old one
and a new one; update first.

```sh
cd ge && git pull && make install:server install:cli      # and the others that are installed
secli service restart qw                                  # when nobody plays: secli players 127.0.0.1:27500
secli install-skills                                      # these pages too
```

Keep `server.cfg`, `servers/`, the hub's `hub.cfg` and its archive in a backup; the rest can be made again.
