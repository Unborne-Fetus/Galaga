# Serve Galaga and community scores together

`game-host.mjs` is an optional deployment entry point. It serves the actual
browser game and its assets at the site root, and `/api/leaderboard` from
the same origin. It does not open a separate scoreboard page or send scores
to any other origin. The former `/play/` address redirects to the game.

Bind the verified Galaga Web build directory as `ASSETS` and a
Galaga-owned D1 database as `DB`. Apply `drizzle/0000_scores.sql` before
deployment and route requests through `game-host.mjs` so that API requests
are not sent to the static asset binding. Use HTTPS. Leave the public
GitHub Pages build alone; Pages does not execute this Worker. This route
needs a Galaga-owned host with both services before global scores are
available. This source does not create or publish that host.

Remote data is limited to voluntarily shared arcade initials, score and
a random retry ID used to avoid duplicate entries. Records indicate
self-reported play, not server-verified scores. Local scores are separate
and stay on the player's device.

```sh
node --test online-leaderboard/worker.test.mjs online-leaderboard/game-host.test.mjs
```
