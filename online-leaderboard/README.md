# Optional Galaga community scoreboard backend

This Worker and SQL migration provide a shared ranked scoreboard usable from
Windows, Linux and the browser. It is separate from the game builds and does
not distribute game images, sound or code. It is not included in public release
automation. There is no default hosted URL.

- The board page is served at `/`, with `GET /api/leaderboard` for the top 25.
- Submit on the board page. Posts are opt-in, same-origin and accept only arcade
  initials, an integer score and a random retry ID. The endpoint stores the
  top 250 entries, including server ordering time; it doesn't store account
  details or device identifiers. No score is sent by opening the board.
- These are self-reported community scores, not verified records. Authenticated
  replay validation or moderation would be separate before ranked competition.

To host: attach a D1 database binding named `DB`, apply
`drizzle/0000_scores.sql`, and deploy `worker.mjs` and `page.mjs` as a Worker.
Serve over HTTPS. Local API/SQLite checks: `node --test online-leaderboard/worker.test.mjs`
with Node 22+.

After deployment, set the Web `galaga-leaderboard-url` meta value when packaging,
or connect from **Global scores** (Shift-click to change). For desktop, set
`GALAGA_LEADERBOARD_URL` and use **F5**. The game can prefill the best earned
local result in a browser URL fragment, which the server cannot see. The board
still requires the player to click **Share score**; no result is sent on open.
