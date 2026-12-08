# HaloStats.cc — OpenCE Service Record & Leaderboards Web App

A Cloudflare Pages + D1 web application inspired by [SpartanRecord.com](https://spartanrecord.com/), built specifically for **OpenCE-Firefight** and wired to `https://halostats.cc`.

## Features
- **4 Global Leaderboard Categories**:
  - **Firefight**: Career Score, Sets Completed, Waves Cleared, Kills (Bosses), K/D Ratio, Best Kill Spree, and Total Medals.
  - **Campaign**: Solo & Co-op Campaign Score, Legendary Clears, Missions Completed, Kills, Max Skulls Active, and Best Full-Run Time.
  - **Multiplayer**: Wins / Matches, Win Rate %, Kills, Deaths, K/D Ratio, and Medals.
  - **Ranked**: Division Tier Badges (`CHAMPION`, `ONYX`, `GOLD`), CSR Skill Rating, Wins / Matches, Ranked K/D, and Win Streaks.
- **Spartan Service Record Drawer (`?player=FF-XXXX-XXXX`)**:
  - Clicking **CHECK LEADERBOARDS** inside Halo CE (`Multiplayer -> Service Record -> Check Leaderboards`) opens `https://halostats.cc/?player=FF-XXXX-XXXX`, automatically loading that Spartan's Service Record, Per-Map Personal Bests, and **38-Medal Cabinet**.
- **Local `firefight_stats.json` Import**:
  - Click **Import JSON** in the top-right header to load any exported `firefight_stats.json` file from your OpenCE save folder.
- **Live Telemetry Endpoint (`POST /api/stats`)**:
  - Included Cloudflare Pages Function (`functions/api/stats.js`) receives automatic end-of-wave and end-of-match JSON telemetry from OpenCE when `stats.web_sync = true` in `config.toml`.

---

## Deploying to `halostats.cc` on Cloudflare Pages

### Option A: Drag & Drop / Direct Upload in Cloudflare Dashboard (Fastest — 60 Seconds)
1. Log into your [Cloudflare Dashboard](https://dash.cloudflare.com/) and go to **Workers & Pages** &rarr; **Create** &rarr; **Pages** &rarr; **Upload assets**.
2. Name the project `halostats-cc` and upload the contents of this `web/halostats-cc/` folder.
3. Once deployed, go to the project's **Custom domains** tab &rarr; **Set up a custom domain** &rarr; enter `halostats.cc` (and `www.halostats.cc`). Cloudflare will automatically configure the DNS records for your domain.

### Option B: Deploy via Wrangler CLI + Cloudflare D1 Database (For Persistent Live Telemetry)
From inside `web/halostats-cc`:
```powershell
# 1. Authenticate Wrangler with your Cloudflare account
npx wrangler login

# 2. (Optional) Create the D1 database for persistent global leaderboards
npx wrangler d1 create halostats-db
# Copy the returned database_id into wrangler.toml, then initialize the schema:
npx wrangler d1 execute halostats-db --remote --file=./schema.sql

# 3. Deploy the site + /api/stats function to Cloudflare Pages
npx wrangler pages deploy . --project-name=halostats-cc
```
Then attach `halostats.cc` under **Workers & Pages -> halostats-cc -> Custom domains**.
