# Deploying `halostats.cc` on Cloudflare Pages & D1

All website and serverless API files are located in [`c:\Users\LeviB\Projects\OpenCE-Firefight\halostats-web\`](file:///c:/Users/LeviB/Projects/OpenCE-Firefight/halostats-web/).

## Directory Structure
- [`index.html`](file:///c:/Users/LeviB/Projects/OpenCE-Firefight/halostats-web/index.html) — Main SpartanRecord.com-style UI with **Campaign**, **Firefight**, **Multiplayer**, and **Ranked** leaderboards, Service Record inspector, Medals Chest, and Live Feed.
- [`styles.css`](file:///c:/Users/LeviB/Projects/OpenCE-Firefight/halostats-web/styles.css) — Halo CE Escape-Menu aesthetic (`#2896ff` rounded border, `#0a2649`->`#050d1c` dark blue gradient, black header bar).
- [`app.js`](file:///c:/Users/LeviB/Projects/OpenCE-Firefight/halostats-web/app.js) — Frontend state controller, query-parameter router (`?tab=firefight&player=<gamertag>`), and live `/api/stats` fetcher.
- [`functions/api/stats.js`](file:///c:/Users/LeviB/Projects/OpenCE-Firefight/halostats-web/functions/api/stats.js) — Cloudflare Pages Function handling `GET /api/stats` and `POST /api/stats` from the OpenCE game client.
- [`schema.sql`](file:///c:/Users/LeviB/Projects/OpenCE-Firefight/halostats-web/schema.sql) — Cloudflare D1 SQLite database schema.
- [`wrangler.toml`](file:///c:/Users/LeviB/Projects/OpenCE-Firefight/halostats-web/wrangler.toml) — Cloudflare Wrangler configuration.

---

## Step-by-Step Deployment to `halostats.cc`

### Option A: Deploy Directly via Cloudflare CLI (`wrangler`)
1. Open a terminal inside `c:\Users\LeviB\Projects\OpenCE-Firefight\halostats-web`:
   ```powershell
   cd c:\Users\LeviB\Projects\OpenCE-Firefight\halostats-web
   npx wrangler login
   ```
2. Create the free Cloudflare D1 SQLite database:
   ```powershell
   npx wrangler d1 create halostats-db
   ```
   Copy the `database_id` printed in the terminal, uncomment the `[[d1_databases]]` block in [`wrangler.toml`](file:///c:/Users/LeviB/Projects/OpenCE-Firefight/halostats-web/wrangler.toml), and paste your `database_id`.
3. Initialize the database tables (`players` and `matches`):
   ```powershell
   npx wrangler d1 execute halostats-db --remote --file=./schema.sql
   ```
4. Deploy the site and `/api/stats` function to Cloudflare Pages:
   ```powershell
   npx wrangler pages deploy . --project-name=halostats-cc --branch=halostats
   ```
5. In your **Cloudflare Dashboard**:
   - Go to **Workers & Pages** -> **`halostats-cc`** -> **Custom domains** -> **Set up a custom domain**.
   - Enter **`halostats.cc`** (and optionally `www.halostats.cc`). Because `halostats.cc` is already on Cloudflare DNS, Cloudflare will automatically configure the DNS records and issue an SSL certificate within ~60 seconds.

### Option B: Drag-and-Drop / Git Upload in Cloudflare Dashboard
1. Go to the **Cloudflare Dashboard** -> **Workers & Pages** -> **Create** -> **Pages**.
2. Upload the `halostats-web` folder (or connect your Git repository with Root Directory set to `halostats-web`).
3. Under **Settings -> Bindings -> Add -> D1 database**, bind variable name `DB` to `halostats-db`.
4. Under **Custom domains**, attach `halostats.cc`.
