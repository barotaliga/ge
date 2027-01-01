---
name: hosting-hub
part-of: hosting
description: "A hub: a website of live servers and demos, its files and what it gives away, a web server with a certificate before it, CrowdSec and fail2ban, its TV and forwarder."
---

# A hub

`sehub` is a website: the servers, who plays, live matches, demos that play in the page, players' results. One program and one folder.

## Tell them first

**A hub with the game's files sends them to visitors**: a page that draws a match needs the map, the models and the sounds, and they come from the user's own
copy of the game, which they may not hand out. By default everything is sent, locked so that it is not simply copied. Ask which they want:

| `hub_download` | Sent | A visitor needs |
| --- | --- | --- |
| `2` | Only what lies in `hub_free`, a folder of free content | Their own copy of the game, picked once on the page "Your files" |
| `1` (the default) | Everything | Nothing |
| `0` | Nothing | Their own copy |

Recommend `2` for a hub on the internet, and `1` only for one at home. It is the user's decision: say what it means, and set what they choose.

**Pictures need one more piece**, the page's player, which is built from the source (`make build:web`) and copied over. Without it the hub still lists servers,
players, results and demos to download, but Watch and Play show nothing. Ask whether they want it before the rest is promised.

<<<<<<< HEAD
**Live matches play in the page too**: the hub carries the TV's stream on its own port, so visitors need nothing of the TV open. The web server before
the hub must pass WebSockets on: Caddy does by itself, nginx needs the two `Upgrade` lines shown below.
=======
**Live matches on a page with a certificate do not draw yet**: a browser refuses the TV's plain stream there. Demos play in the page, and a live match plays in the game
(`se -tv <host>:27950`, which the card says). Do not promise more.
>>>>>>> origin/main

## Set it up

A folder of its own, and its settings in `hub.cfg` there:

```
// hub.cfg: this community's hub
hub_http 28080                     // the web server in front asks here; closed to the outside
hub_games "q1"                     // q1 q2 q3 rtcw; "" all
hub_servers "203.0.113.7:27500"    // yours, by the address players use; a range: 203.0.113.7:27500-27505
hub_browse_master ""               // "shared": every public Quake server too
hub_browse_master_q2 ""
hub_browse_master_q3 ""
hub_serve_master 27900             // the TV and the forwarder report here
hub_content "/home/games/data"     // the folder holding q1, q2, q3: secli path data
hub_download 2
hub_free "free"                    // what 2 sends: make the folder, empty is fine
hub_demos "/home/games/data"       // where servers record
hub_archive "archive"              // demos are kept here
hub_keep_gb 20
hub_viewer "viewer"                // the page's player; leave the line out until the folder is there
```

```sh
cd <the folder> && mkdir -p free && sehub                        # http://localhost:28080 on this machine
sehub --cfg-trace                               # which files set what
curl -s http://localhost:28080/v1/servers       # the same in numbers: your server is there, "answered": true
secli service add hub --folder=<the folder> -- sehub
```

`hub_viewer` is built from the source with `make build:web` (`build/web/shooters_edge_viewer`), from the same version as the hub.

**One address for everything.** A server's card, its TV and its forwarder find each other by address, and visitors' browsers use the same one. So the public address
goes in `hub_servers`, in every `--watch`, `--allow` and `--master`, never `127.0.0.1`, though all of it runs on this machine. At home it is the machine's address on the
network. `hub_ip 127.0.0.1` keeps port 28080 to this machine, for a hub behind a web server or for the user alone; it still asks every server. Without it the
firewall is what keeps visitors off that port: open only what § Ports names.

## TV, and play from the page

Both on the same machine, reporting to the hub's own list:

```sh
setv --port=27950 --watch=203.0.113.7:27500 --web=27951 --master=203.0.113.7:27900
sefwd --port=27800 --allow=203.0.113.7 --webtransport=4433 --websocket=4434 --master=203.0.113.7:27900
```

Within a minute the server's card has Watch, then Play here. An entry under a wrong address stays until the hub is started again.

### Ports

| Open to everyone | For |
| --- | --- |
| UDP 27500 | the server |
| TCP 80 and 443 | the page, through the web server |
| UDP 27950 | the TV, for people with the game |
| UDP 27800 and 4433 | the forwarder, for the game and for the page |

Closed to the outside: 28080 (the hub behind its web server) and 27900 (the list, asked from this machine; open it only for a TV or a server on another one).

## On the internet: a name and a certificate

Browsers draw the game only on a page that came over https, so a hub for others needs a name and a web server before it. With Caddy the certificate takes care
of itself:

```
hub.example.org {
	reverse_proxy 127.0.0.1:28080
}
```

With nginx (then `sudo certbot --nginx -d hub.example.org` for the certificate):

```nginx
server {
    listen 80;
    server_name hub.example.org;
    location / {
        proxy_pass http://127.0.0.1:28080;
        proxy_http_version 1.1;
        proxy_set_header Host $host;
        proxy_set_header X-Forwarded-For $remote_addr;
        proxy_set_header Upgrade $http_upgrade;
        proxy_set_header Connection $connection_upgrade;
        proxy_buffering off;            # a live page is one long answer
        proxy_read_timeout 1h;
    }
}
```

with, once, outside every `server`: `map $http_upgrade $connection_upgrade { default upgrade; '' ''; }`. Before that, the user points the name at the
machine at their domain's provider, and TCP 80 and 443 are open. `X-Forwarded-For` matters: without it every visitor looks like one to the hub.

A server on another machine sends its demos in by itself: the hub lists its key in `hub_demo_servers`, and the server has `sv_demo_master <the hub>`.

## Visitors banned by CrowdSec or fail2ban

A page that draws a match asks for a few packs of files at once. A hub from before those packs sent hundreds of small ones in seconds, which CrowdSec's
`http-crawl-non_statics` takes for a crawler: update the hub first. Who is banned, by what, and let in again:

```sh
sudo cscli alerts list; sudo cscli decisions list
sudo cscli decisions delete --ip <address>
```

If it still happens, let the hub's game files through and nothing else, in `/etc/crowdsec/parsers/s02-enrich/ge-hub.yaml`, then `sudo systemctl reload crowdsec`:

```yaml
name: local/ge-hub
description: "A game hub's own files, sent to a page that draws a match"
whitelist:
  reason: "the hub's game files"
  expression:
    - "evt.Meta.service == 'http' && evt.Meta.http_verb == 'GET' && evt.Meta.http_status in ['200', '304'] && evt.Parsed.request startsWith '/content/'"
```

fail2ban's own rules leave a hub alone; one that counts every request takes `ignoreregex = ^<HOST> .* "GET /content/[^"]*" (200|304)`. Behind a further proxy the web server
must log the visitor's own address (nginx: `real_ip_header`), or one visitor's ban is everybody's.

## Prove it

From a phone off the home network: the page opens over https, the server's card shows its name and map, a demo plays in the page, and the card says
how to watch and play with the game. Then tell the user what is open, where the archive lies, and that the hub and its servers are updated together.
