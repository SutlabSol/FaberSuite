/**
 * HaloStats.cc Multi-Game Hubs & Global/Per-Game Locker (v5.9.0)
 *
 * Plugs cleanly into the existing UNSC Waypoint Command shell without
 * modifying core social/voice/seasons/lobby logic in app.js.
 * Talks directly to `/api/game_hubs` for:
 *  - Compartmentalized Halo CE, Halo 2, Halo 3, Halo 3: ODST & Halo: Reach hubs
 *  - Authoritative 1,000G MCC-mirrored achievement checklists per title
 *  - Global Identity (Nameplate + Emblem + Service Tag shared across ALL 5 games)
 *  - Per-Game Character Customization Loadouts (strictly isolated per title)
 */
(function () {
  "use strict";

  const SESSION_KEY = "halostats_genesis_session_v2";
  const GAME_ORDER = ["faberce", "faberh2", "faberh3", "faberodst", "faberhr"];
  const VIEW_TO_GAME = {
    hub_ce: "faberce",
    hub_h2: "faberh2",
    hub_h3: "faberh3",
    hub_odst: "faberodst",
    hub_reach: "faberhr"
  };

  const DEFAULT_META = {
    faberce: {
      game_id: "faberce", view: "hub_ce", name: "Halo CE", full_name: "Halo: Combat Evolved",
      suite_label: "FaberCE · SPV3.4 · Stubbs", engine: "OpenGL · game_id=1",
      accent: "#38bdf8", rgb: "56,189,248", banner: "art/card_faberce.jpg",
      tagline: "Positive progression, OpenForge studio maps & 1:1 MCC CE achievements",
      skulls: ["Iron", "Mythic", "Boom", "Bandanna", "Fog", "Famine", "Black Eye", "Eye Patch", "Recession", "Malfunction", "Anger", "Foreign", "Grunt Birthday"]
    },
    faberh2: {
      game_id: "faberh2", view: "hub_h2", name: "Halo 2", full_name: "Halo 2 Classic",
      suite_label: "FaberH2 · Xbox / MCC", engine: "Vulkan · game_id=2",
      accent: "#48a8ff", rgb: "72,168,255", banner: "art/card_faberh2.jpg",
      tagline: "Authentic 1–50 Skill ranks, dual-wield mastery, 14 missions & 14 OG Xbox skulls",
      playlists: ["Team Hardcore", "Team Slayer", "Team Snipers", "Team SWAT", "Rumble Pit", "Big Team Battle"],
      weapons: ["BR-55 Battle Rifle", "Sniper Rifle (S2 AM)", "Energy Sword", "Dual SMGs (M7)", "Dual Needlers", "Noob Combo (PP + BR)"],
      missions: [
        { n: 1, name: "The Armory", par: "05:00" }, { n: 2, name: "Cairo Station", par: "15:00" },
        { n: 3, name: "Outskirts", par: "15:00" }, { n: 4, name: "Metropolis", par: "15:00" },
        { n: 5, name: "The Arbiter", par: "15:00" }, { n: 6, name: "The Oracle", par: "20:00" },
        { n: 7, name: "Delta Halo", par: "15:00" }, { n: 8, name: "Regret", par: "15:00" },
        { n: 9, name: "Sacred Icon", par: "15:00" }, { n: 10, name: "Quarantine Zone", par: "15:00" },
        { n: 11, name: "Gravemind", par: "20:00" }, { n: 12, name: "Uprising", par: "15:00" },
        { n: 13, name: "High Charity", par: "15:00" }, { n: 14, name: "The Great Journey", par: "20:00" }
      ],
      skulls: ["Envy", "Assassins", "Thunderstorm", "Famine", "Catch", "Iron", "Blind", "Black Eye", "Tough Luck", "Ghost", "Anger", "Sputnik", "Mythic", "Grunt Birthday"]
    },
    faberh3: {
      game_id: "faberh3", view: "hub_h3", name: "Halo 3", full_name: "Halo 3",
      suite_label: "FaberH3 · Xbox 360 / MCC", engine: "Vulkan · game_id=3",
      accent: "#ebb234", rgb: "235,178,52", banner: "art/card_faberh3.jpg",
      tagline: "Highest Skill 1–50, Military EXP, Vidmaster Challenges & classic medals",
      vidmasters: [
        { key: "annual", name: "Annual", game: "H3", desc: "4-player Ghost run on Halo (Legendary, Iron)" },
        { key: "lightswitch", name: "Lightswitch", game: "H3", desc: "Reach Lieutenant in any EXP playlist" },
        { key: "brainpan", name: "Brainpan", game: "H3", desc: "Collect all Mythic map pack skulls" },
        { key: "seven_on_seven", name: "7 on the 7th", game: "H3", desc: "Enter a playlist with 7 EXP on the 7th" },
        { key: "classic", name: "Classic", game: "ODST", desc: "Finish any level solo Legendary without firing or grenades" },
        { key: "deja_vu", name: "Déjà Vu", game: "ODST", desc: "Complete Coastal Highway on 4-player Legendary w/ Iron" },
        { key: "endure", name: "Endure", game: "ODST", desc: "Pass the 4th set in 4-player Heroic Firefight" }
      ],
      missions: [
        { n: 1, name: "Sierra 117", par: 15000 }, { n: 2, name: "Crow's Nest", par: 20000 },
        { n: 3, name: "Tsavo Highway", par: 20000 }, { n: 4, name: "The Storm", par: 25000 },
        { n: 5, name: "Floodgate", par: 15000 }, { n: 6, name: "The Ark", par: 35000 },
        { n: 7, name: "The Covenant", par: 40000 }, { n: 8, name: "Cortana", par: 15000 },
        { n: 9, name: "Halo", par: 20000 }
      ],
      skulls: [
        { name: "Iron", tier: "Gold" }, { name: "Black Eye", tier: "Gold" }, { name: "Tough Luck", tier: "Gold" },
        { name: "Catch", tier: "Gold" }, { name: "Fog", tier: "Gold" }, { name: "Famine", tier: "Gold" },
        { name: "Thunderstorm", tier: "Gold" }, { name: "Tilt", tier: "Gold" }, { name: "Mythic", tier: "Gold" },
        { name: "Blind", tier: "Silver" }, { name: "Cowbell", tier: "Silver" }, { name: "Grunt Birthday", tier: "Silver" },
        { name: "IWHBYD", tier: "Silver" }
      ],
      medals: ["Perfection", "Extermination", "Killionaire", "Steaktacular", "Splatter Spree", "Overkill", "Sticky Kill", "Sniper Kill"]
    },
    faberodst: {
      game_id: "faberodst", view: "hub_odst", name: "Halo 3: ODST", full_name: "Halo 3: ODST",
      suite_label: "FaberODST · Firefight", engine: "Vulkan · game_id=4",
      accent: "#f5c430", rgb: "245,196,48", banner: "art/card_faberodst.jpg",
      tagline: "8-map Firefight 200k matrix, 30/30 Sadie's Story Audio Logs & Mombasa Streets",
      firefight_maps: ["Crater", "Lost Platoon", "Rally Point", "Security Zone", "Alpha Site", "Windward", "Chasm Ten", "Last Exit"],
      missions: ["Mombasa Streets", "Tayari Plaza", "Uplift Reserve", "Kizingo Boulevard", "ONI Alpha Site", "NMPD HQ", "Kikowani Station", "Data Hive", "Coastal Highway"],
      audio_log_districts: [
        "Tayari Plaza", "Uplift Reserve", "Kizingo Blvd", "ONI Alpha Site", "NMPD HQ", "Mombasa Core",
        "Sector 04", "Sector 05", "Sector 06", "Sector 07", "Sector 08", "Sector 09",
        "Sector 10", "Data Hive Entry", "Plaza North", "Bazaar West", "Rail Overpass", "Old Town",
        "Police HQ", "Parkside", "Bridge East", "Harbor Dock", "Sub-Level 2", "Sub-Level 3",
        "Metro Hub", "Kikowani Gate", "Tower Roof", "Service Bay", "Data Hive Core", "Superintendent Vault"
      ]
    },
    faberhr: {
      game_id: "faberhr", view: "hub_reach", name: "Halo: Reach", full_name: "Halo: Reach",
      suite_label: "FaberHR · ReXGlue / MCC", engine: "Vulkan · game_id=5",
      accent: "#78c6e0", rgb: "120,198,224", banner: "art/card_faberhr.jpg",
      tagline: "Credits (cR) Armory, Iron-to-Onyx Commendations & Arena / Invasion / BTB splits",
      commendations: [
        { key: "headshot", name: "Headshot", mode: "MP", max: 2500 },
        { key: "trigger_man", name: "Trigger Man", mode: "Campaign", max: 2000 },
        { key: "splatter", name: "Splatter", mode: "MP", max: 250 },
        { key: "walking_tank", name: "Walking Tank", mode: "Firefight", max: 500 },
        { key: "flawless_cowboy", name: "Flawless Cowboy", mode: "MP", max: 100 },
        { key: "target_locator", name: "Target Locator", mode: "Campaign", max: 400 },
        { key: "downshift", name: "Downshift", mode: "MP", max: 250 },
        { key: "perfectionist", name: "Perfectionist", mode: "MP", max: 25 }
      ],
      modes: ["Arena (MLG / Team)", "Invasion (6v6)", "Big Team Battle", "Firefight Arcade"]
    }
  };

  const EMBLEM_COLORS = ["#475569", "#dc2626", "#2563eb", "#38bdf8", "#4d7c0f", "#f5b041", "#d97706", "#e2e8f0", "#7c3aed", "#0d9488", "#0f172a", "#22c55e", "#fb7185", "#94a3b8", "#eab308", "#1e3a8a", "#065f46", "#991b1b"];
  const NAMEPLATE_CHOICES = [
    { id: 0, file: "nameplates/np_00.png", label: "UNSC Standard" },
    { id: 1, file: "nameplates/np_01.png", label: "Vanguard" },
    { id: 5, file: "nameplates/np_05.png", label: "Silent Cartographer" },
    { id: 10, file: "nameplates/np_10.png", label: "Noble" },
    { id: 12, file: "nameplates/np_12.png", label: "Orbital Drop" },
    { id: 24, file: "nameplates/np_24.png", label: "Forerunner Relic" }
  ];
  const EMBLEM_SHAPES = [
    { id: 0, label: "Mark VI" },
    { id: 1, label: "Valiant" },
    { id: 2, label: "Phoenix" },
    { id: 3, label: "Trident" },
    { id: 4, label: "Valkyrie" },
    { id: 5, label: "LASO Skull" }
  ];

  const DEFAULT_ARMOR = {
    faberce: { variant: "Mark V Classic", color: "#4d7c0f", trim: "#f5b041", visor: "#f5b041" },
    faberh2: { species: "Spartan", primary: "#2563eb", secondary: "#e2e8f0", visor: "#f5b041" },
    faberh3: { species: "Spartan", helmet: "Mark VI", chest: "Mark VI", leftShoulder: "Mark VI", rightShoulder: "Mark VI", primary: "#475569", secondary: "#38bdf8", visor: "#f5b041" },
    faberodst: { character: "The Rookie", primary: "#475569", trim: "#f5c430", visor: "#38bdf8" },
    faberhr: { species: "Spartan", helmet: "Mark V [B]", attachment: "None", chest: "Default", leftShoulder: "Default", rightShoulder: "Default", visor: "Gold", effect: "None", voice: "Noble Six", primary: "#0f172a", secondary: "#78c6e0" }
  };

  const mgState = {
    loaded: false,
    loading: false,
    activeView: null,
    subTab: { faberce: "overview", faberh2: "ranks", faberh3: "service", faberodst: "firefight", faberhr: "rank" },
    achFilter: { faberce: "all", faberh2: "all", faberh3: "all", faberodst: "all", faberhr: "all" },
    ceEdition: "all",
    selectedLog: 1,
    lockerGame: "faberh3",
    data: {
      games: DEFAULT_META,
      achievement_defs: {},
      armor_schemas: {},
      online_by_game: {},
      lobbies_by_game: {},
      global_identity: { nameplate: 0, emblem_fg: 0, emblem_bg: 1, emblem_toggle: 1, emblem_c1: 3, emblem_c2: 5, emblem_c3: 10, service_tag: "FABR" },
      armor_loadouts: JSON.parse(JSON.stringify(DEFAULT_ARMOR)),
      player_profiles: {},
      combined_gamerscore: 0
    }
  };

  function esc(s) {
    return String(s ?? "").replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
  }

  function readSession() {
    try {
      const raw = JSON.parse(localStorage.getItem(SESSION_KEY) || "null");
      if (raw && raw.account && raw.token) {
        const dev = Array.isArray(raw.account.linked_devices) && raw.account.linked_devices.length
          ? raw.account.linked_devices[0].device_id
          : raw.account.user_id;
        return { account: raw.account, token: raw.token, playerId: String(dev || raw.account.user_id || "").toUpperCase() };
      }
    } catch (_) {}
    return { account: null, token: "", playerId: "" };
  }

  function toast(msg, isErr) {
    document.querySelector(".mg-toast")?.remove();
    const el = document.createElement("div");
    el.className = "mg-toast" + (isErr ? " err" : "");
    el.textContent = msg;
    document.body.appendChild(el);
    setTimeout(() => el.remove(), 2800);
  }

  function nameplateUrl(id) {
    const n = Math.max(0, Math.min(511, Number(id || 0)));
    return `nameplates/np_${String(n).padStart(2, "0")}.png`;
  }

  function renderEmblemSVG(ident, size) {
    const s = size || 40;
    const fg = Number(ident.emblem_fg || 0) % 6;
    const primary = EMBLEM_COLORS[Number(ident.emblem_c1 ?? 3) % EMBLEM_COLORS.length];
    const secondary = EMBLEM_COLORS[Number(ident.emblem_c2 ?? 5) % EMBLEM_COLORS.length];
    const bg = EMBLEM_COLORS[Number(ident.emblem_c3 ?? 10) % EMBLEM_COLORS.length];
    let path = "";
    if (fg === 1) path = `<path d="M50 16 L76 28 L72 60 L50 82 L28 60 L24 28 Z" fill="${primary}"/><path d="M50 26 L65 34 L62 56 L50 70 L38 56 L35 34 Z" fill="${secondary}"/>`;
    else if (fg === 2) path = `<path d="M50 18 L60 40 L84 32 L68 54 L80 76 L50 66 L20 76 L32 54 L16 32 L40 40 Z" fill="${primary}"/><circle cx="50" cy="48" r="10" fill="${secondary}"/>`;
    else if (fg === 3) path = `<path d="M50 16 L58 34 L54 34 L54 78 L46 78 L46 34 L42 34 Z" fill="${primary}"/><path d="M28 24 L36 38 L36 52 L50 56 L64 52 L64 38 L72 24 L62 28 L58 46 L50 48 L42 46 L38 28 Z" fill="${secondary}"/>`;
    else if (fg === 4) path = `<path d="M16 34 L46 28 L50 18 L54 28 L84 34 L66 50 L50 78 L34 50 Z" fill="${primary}"/><polygon points="50,30 62,48 50,64 38,48" fill="${secondary}"/>`;
    else if (fg === 5) path = `<path d="M50 18 C32 18 22 30 22 46 C22 57 29 63 34 66 L34 78 L66 78 L66 66 C71 63 78 57 78 46 C78 30 68 18 50 18 Z" fill="${primary}"/><ellipse cx="39" cy="46" rx="7" ry="8" fill="${bg}"/><ellipse cx="61" cy="46" rx="7" ry="8" fill="${bg}"/>`;
    else path = `<path d="M24 28 L50 16 L76 28 L80 56 L64 76 L36 76 L20 56 Z" fill="${primary}"/><path d="M30 42 L70 42 L64 56 L36 56 Z" fill="${secondary}"/>`;
    return `<svg viewBox="0 0 100 100" width="${s}" height="${s}" style="display:block;width:100%;height:100%;" aria-hidden="true"><rect width="100" height="100" fill="${bg}"/>${path}</svg>`;
  }

  function renderSkillCrest(lv, color) {
    return `<div class="mg-skill-crest">
      <svg viewBox="0 0 60 60" width="48" height="48" aria-hidden="true">
        <polygon points="30,3 54,14 54,36 30,57 6,36 6,14" fill="rgba(8,14,26,0.95)" stroke="${color}" stroke-width="2.6"/>
        <polygon points="30,8 48,17 48,34 30,51 12,34 12,17" fill="${color}" fill-opacity="0.18"/>
      </svg>
      <span>${esc(lv)}</span>
    </div>`;
  }

  function renderArmorSVG(gid) {
    const cfg = mgState.data.armor_loadouts[gid] || DEFAULT_ARMOR[gid] || {};
    const primary = cfg.primary || cfg.color || "#475569";
    const secondary = cfg.secondary || cfg.trim || "#38bdf8";
    let visorHex = "#f5b041";
    if (typeof cfg.visor === "string") {
      if (cfg.visor.startsWith("#")) visorHex = cfg.visor;
      else if (cfg.visor === "Silver") visorHex = "#cbd5e1";
      else if (cfg.visor === "Blue") visorHex = "#38bdf8";
      else if (cfg.visor === "Black") visorHex = "#1e293b";
    }
    if (cfg.species === "Elite") {
      return `<svg viewBox="0 0 220 220" width="180" height="180" style="display:block;margin:0 auto;" aria-hidden="true">
        <path d="M52 192 L66 132 L110 116 L154 132 L168 192 Z" fill="${primary}" stroke="${secondary}" stroke-width="2.5"/>
        <path d="M74 114 L110 42 L146 114 L126 128 L110 112 L94 128 Z" fill="${primary}" stroke="${secondary}" stroke-width="2.5"/>
        <path d="M88 78 L110 68 L132 78 L124 94 L110 88 L96 94 Z" fill="${visorHex}" opacity="0.92"/>
      </svg>`;
    }
    return `<svg viewBox="0 0 220 220" width="180" height="180" style="display:block;margin:0 auto;" aria-hidden="true">
      <path d="M36 196 L48 134 L82 122 L138 122 L172 134 L184 196 Z" fill="${primary}" stroke="${secondary}" stroke-width="2.5"/>
      <path d="M32 140 L54 126 L68 158 L38 164 Z" fill="${secondary}" opacity="0.9"/>
      <path d="M188 140 L166 126 L152 158 L182 164 Z" fill="${secondary}" opacity="0.9"/>
      <rect x="86" y="136" width="48" height="30" rx="6" fill="#0b1220" stroke="${secondary}" stroke-width="2"/>
      <path d="M74 66 L110 46 L146 66 L150 102 L128 124 L92 124 L70 102 Z" fill="${primary}" stroke="${secondary}" stroke-width="2.5"/>
      <path d="M81 80 L139 80 L132 100 L88 100 Z" fill="${visorHex}" stroke="#fff" stroke-opacity="0.28"/>
      ${gid === "faberhr" && cfg.effect === "Blue Flames" ? `<path d="M84 54 Q96 20 110 42 Q122 14 138 52" fill="none" stroke="#38bdf8" stroke-width="4" stroke-linecap="round"/>` : ""}
    </svg>`;
  }

  function jumpToView(viewName) {
    if (typeof window.setActiveView === "function") window.setActiveView(viewName);
    else {
      document.querySelectorAll("[data-view]").forEach((b) => {
        if (b.getAttribute("data-view") === viewName) b.click();
      });
    }
    window.scrollTo({ top: 0, behavior: "smooth" });
  }

  async function loadHubData() {
    if (mgState.loading) return;
    mgState.loading = true;
    const sess = readSession();
    try {
      const qs = sess.playerId ? `?game=all&player_id=${encodeURIComponent(sess.playerId)}` : "?game=all";
      const res = await fetch(`/api/game_hubs${qs}`);
      if (res.ok) {
        const json = await res.json();
        if (json && json.ok) {
          mgState.data.achievement_defs = json.achievement_defs || {};
          mgState.data.armor_schemas = json.armor_schemas || {};
          mgState.data.online_by_game = json.online_by_game || {};
          mgState.data.lobbies_by_game = json.lobbies_by_game || {};
          mgState.data.player_profiles = json.player_profiles || {};
          mgState.data.combined_gamerscore = Number(json.combined_gamerscore || 0);
          if (json.global_identity) mgState.data.global_identity = json.global_identity;
          if (json.armor_loadouts) {
            for (const gid of GAME_ORDER) {
              mgState.data.armor_loadouts[gid] = { ...DEFAULT_ARMOR[gid], ...(json.armor_loadouts[gid] || {}) };
            }
          }
          mgState.loaded = true;
        }
      }
    } catch (_) {}
    mgState.loading = false;
    renderHomeStrip();
    if (mgState.activeView) renderActiveHub(mgState.activeView);
  }

  function getProfile(gid) {
    return mgState.data.player_profiles[gid] || { gamerscore: 0, stats: {}, achievements: {} };
  }

  function renderHomeStrip() {
    const mount = document.getElementById("homeMultiGameStrip");
    if (!mount) return;
    const totalGs = GAME_ORDER.reduce((s, g) => s + Number(getProfile(g).gamerscore || 0), 0);
    mount.innerHTML = `
      <div class="mg-strip-head">
        <h2>COMPARTMENTALIZED GAME HUBS (5 TITLES &bull; ${totalGs.toLocaleString()} / 5,000G)</h2>
        <button type="button" class="panel-tag clickable-tag" data-mg-jump="hub_locker">Global Nameplate &amp; Per-Game Locker &rarr;</button>
      </div>
      <div class="mg-grid-hubs">
        ${GAME_ORDER.map((gid) => {
          const m = DEFAULT_META[gid];
          const online = Number(mgState.data.online_by_game[gid] || 0);
          const lobbies = Number(mgState.data.lobbies_by_game[gid] || 0);
          const gs = Number(getProfile(gid).gamerscore || 0);
          const pct = Math.min(100, Math.round((gs / 1000) * 100));
          return `
            <article class="mg-hub-tile" style="border-color:rgba(${m.rgb},0.34);">
              <div class="mg-hub-banner">
                <img src="${m.banner}" alt="${esc(m.full_name)}" loading="lazy" />
                <div class="mg-hub-overlay">
                  <div style="display:flex;justify-content:space-between;gap:6px;">
                    <span class="mg-badge" style="border-color:${m.accent};">${esc(m.name)}</span>
                    <span class="mg-badge" style="color:${online > 0 ? '#4ade80' : '#9db4d4'};">&bull; ${online} online</span>
                  </div>
                  <div style="font-family:var(--font-display);font-size:1.2rem;font-weight:700;color:#fff;">${esc(m.full_name)}</div>
                </div>
              </div>
              <div class="mg-hub-body">
                <div class="mg-note">${esc(m.tagline)}</div>
                <div>
                  <div style="display:flex;justify-content:space-between;font-family:var(--font-mono);font-size:0.7rem;margin-bottom:4px;">
                    <span style="color:var(--text-dim);">${lobbies} lobbies</span>
                    <span style="color:var(--gold);">${gs} / 1,000G</span>
                  </div>
                  <div class="mg-bar"><div style="width:${pct}%;background:${m.accent};"></div></div>
                </div>
                <button type="button" class="mg-btn" data-mg-jump="${m.view}" style="width:100%;border-color:rgba(${m.rgb},0.48);background:rgba(${m.rgb},0.14);">Enter ${esc(m.name)} Hub &rarr;</button>
              </div>
            </article>`;
        }).join("")}
      </div>`;
    mount.querySelectorAll("[data-mg-jump]").forEach((b) => {
      b.onclick = () => jumpToView(b.getAttribute("data-mg-jump"));
    });
  }

  function renderHero(gid, extraKpi) {
    const m = DEFAULT_META[gid];
    const p = getProfile(gid);
    const defs = mgState.data.achievement_defs[gid] || [];
    const unlockedMap = p.achievements || {};
    const doneCnt = defs.filter((d) => Number(unlockedMap[d.key] || 0) > 0).length;
    const online = Number(mgState.data.online_by_game[gid] || 0);
    return `
      <section class="mg-hero" style="border-color:rgba(${m.rgb},0.44);">
        <img class="mg-hero-bg" src="${m.banner}" alt="${esc(m.full_name)}" />
        <div class="mg-hero-scrim"></div>
        <div class="mg-hero-inner">
          <div>
            <div class="mg-badges">
              <span class="mg-badge" style="border-color:${m.accent};color:${m.accent};">${esc(m.engine)}</span>
              <span class="mg-badge">${esc(m.suite_label)}</span>
              <span class="mg-badge" style="color:${online > 0 ? '#4ade80' : '#9db4d4'};">&bull; ${online} online</span>
            </div>
            <h1 class="mg-hero-title">${esc(m.full_name)} Hub</h1>
            <p class="mg-hero-desc">${esc(m.tagline)}</p>
          </div>
          <div class="mg-hero-kpis">
            ${extraKpi || ""}
            <div class="mg-hero-kpi">
              <div class="lbl">MCC GAMERSCORE</div>
              <div class="val gold">${Number(p.gamerscore || 0)}<span style="font-size:0.78rem;color:var(--text-dim);"> / 1,000G</span></div>
            </div>
            <div class="mg-hero-kpi">
              <div class="lbl">ACHIEVEMENTS</div>
              <div class="val">${doneCnt}<span style="font-size:0.78rem;color:var(--text-dim);"> / ${defs.length || "—"}</span></div>
            </div>
          </div>
        </div>
      </section>`;
  }

  function renderAchPanel(gid) {
    const m = DEFAULT_META[gid];
    const prof = getProfile(gid);
    const defs = mgState.data.achievement_defs[gid] || [];
    const unlockedMap = prof.achievements || {};
    const stats = prof.stats || {};
    const nativeGs = Number(stats.native_gamerscore || 0);
    const nativeList = Array.isArray(stats.native_achievements) ? stats.native_achievements : [];
    const nativeBadge = (nativeGs > 0 || nativeList.length > 0)
      ? `<span class="mg-badge" style="border-color:rgba(74,222,128,0.45);color:#4ade80;margin-left:8px;">Xbox SPA Synced: ${nativeList.length} unlocked (${nativeGs}G)</span>`
      : "";
    const filter = mgState.achFilter[gid] || "all";
    if (!defs.length) {
      return `<div class="mg-card mg-card-pad">
        <h3 style="font-family:var(--font-display);font-size:1.25rem;color:#fff;">1:1 MCC-Mirrored Achievements${nativeBadge}</h3>
        <p class="mg-note" style="margin-top:6px;">Halo CE tracks its existing 39-achievement 1,000G catalog inside Leaderboards &rarr; Service Record.</p>
        <button type="button" class="mg-btn" style="margin-top:10px;" data-mg-jump="directory">Open Halo CE Service Records &rarr;</button>
      </div>`;
    }
    const cats = ["all", "unlocked", "locked", ...new Set(defs.map((d) => d.cat))];
    const list = defs.filter((d) => {
      const done = Number(unlockedMap[d.key] || 0) > 0;
      if (filter === "unlocked" && !done) return false;
      if (filter === "locked" && done) return false;
      if (!["all", "unlocked", "locked"].includes(filter) && d.cat !== filter) return false;
      return true;
    });
    return `
      <div class="mg-card mg-card-pad" style="display:flex;flex-direction:column;gap:12px;">
        <div style="display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:10px;">
          <div>
            <h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;">1:1 MCC-Mirrored Achievements (1,000G Total)${nativeBadge}</h3>
            <div class="mg-note">Showing ${list.length} of ${defs.length} authoritative achievements for ${esc(m.full_name)}.</div>
          </div>
          <div class="mg-tabs" style="--mg-accent:${m.accent};">
            ${cats.map((c) => `<button type="button" class="mg-tab ${filter === c ? "active" : ""}" data-ach-gid="${gid}" data-ach-cat="${esc(c)}">${esc(c.toUpperCase())}</button>`).join("")}
          </div>
        </div>
        <div class="mg-grid-2">
          ${list.map((d) => {
            const done = Number(unlockedMap[d.key] || 0) > 0;
            return `<div class="mg-ach-card ${done ? "unlocked" : ""}">
              <div>
                <div class="mg-ach-name">${esc(d.name)} <span class="mg-badge" style="margin-left:4px;">${esc(d.cat.toUpperCase())}</span></div>
                <div class="mg-ach-desc">${esc(d.desc)}</div>
              </div>
              <div class="mg-ach-pts">
                <div style="color:${done ? 'var(--gold)' : 'var(--text-muted)'};font-weight:700;">${d.g}G</div>
                <div style="font-size:0.62rem;color:${done ? '#4ade80' : 'var(--text-muted)'};">${done ? "UNLOCKED" : "LOCKED"}</div>
              </div>
            </div>`;
          }).join("")}
        </div>
      </div>`;
  }

  function renderHubCE() {
    const m = DEFAULT_META.faberce;
    const tab = mgState.subTab.faberce;
    return `<div class="mg-wrap" style="--mg-accent:${m.accent};">
      ${renderHero("faberce")}
      <div class="mg-tabs">
        <button class="mg-tab ${tab === "overview" ? "active" : ""}" data-sub-gid="faberce" data-sub-tab="overview">Overview</button>
        <button class="mg-tab ${tab === "skulls" ? "active" : ""}" data-sub-gid="faberce" data-sub-tab="skulls">Skulls (13)</button>
        <button class="mg-tab" data-mg-jump="directory">CE Leaderboards &rarr;</button>
        <button class="mg-tab" data-mg-jump="packs">OpenForge Workshop &rarr;</button>
      </div>
      ${tab === "skulls" ? `
        <div class="mg-card mg-card-pad">
          <h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:10px;">Halo CE Skulls</h3>
          <div class="mg-grid-skulls">${m.skulls.map((s) => `<div class="mg-sub" style="text-align:center;"><strong style="color:#fff;font-size:0.84rem;">${esc(s)}</strong></div>`).join("")}</div>
        </div>` : `
        <div class="mg-card mg-card-pad" style="display:flex;flex-direction:column;gap:12px;">
          <h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;">Compartmentalized Halo CE Editions</h3>
          <div class="mg-grid-4">
            <div class="mg-sub"><div class="mg-note">FaberCE</div><div style="font-weight:700;color:#fff;margin-top:2px;">Multiplayer &amp; Firefight</div></div>
            <div class="mg-sub"><div class="mg-note">Halo SPV3.4</div><div style="font-weight:700;color:#fff;margin-top:2px;">Campaign Overhaul</div></div>
            <div class="mg-sub"><div class="mg-note">Stubbs</div><div style="font-weight:700;color:#fff;margin-top:2px;">Co-Op &amp; Extras</div></div>
            <div class="mg-sub"><div class="mg-note">OpenForge Studio</div><div style="font-weight:700;color:var(--gold);margin-top:2px;">Custom Map Tool</div></div>
          </div>
          <div style="display:flex;gap:10px;flex-wrap:wrap;">
            <button type="button" class="mg-btn primary" data-mg-jump="directory">Open Full CE Leaderboards</button>
            <button type="button" class="mg-btn" data-mg-jump="hub_locker">Customize CE Armor</button>
          </div>
        </div>
        ${renderAchPanel("faberce")}`}
    </div>`;
  }

  function renderHubH2() {
    const m = DEFAULT_META.faberh2;
    const tab = mgState.subTab.faberh2;
    const stats = getProfile("faberh2").stats || {};
    const skills = stats.skills || {};
    const weapons = stats.weapons || {};
    return `<div class="mg-wrap" style="--mg-accent:${m.accent};">
      ${renderHero("faberh2")}
      <div class="mg-tabs">
        <button class="mg-tab ${tab === "ranks" ? "active" : ""}" data-sub-gid="faberh2" data-sub-tab="ranks">1–50 Skill Ranks</button>
        <button class="mg-tab ${tab === "weapons" ? "active" : ""}" data-sub-gid="faberh2" data-sub-tab="weapons">Weapon Mastery</button>
        <button class="mg-tab ${tab === "campaign" ? "active" : ""}" data-sub-gid="faberh2" data-sub-tab="campaign">Campaign (14)</button>
        <button class="mg-tab ${tab === "skulls" ? "active" : ""}" data-sub-gid="faberh2" data-sub-tab="skulls">OG Xbox Skulls (14)</button>
        <button class="mg-tab ${tab === "ach" ? "active" : ""}" data-sub-gid="faberh2" data-sub-tab="ach">Achievements (1,000G)</button>
      </div>
      ${tab === "ranks" ? `<div class="mg-grid-3">${m.playlists.map((pl) => {
        const lv = Number(skills[pl] || 0);
        return `<div class="mg-card mg-card-pad"><div class="mg-skill-wrap">${renderSkillCrest(lv || "—", lv >= 40 ? "#f5b041" : m.accent)}<div><div style="font-family:var(--font-display);font-size:1.12rem;font-weight:700;color:#fff;">${esc(pl)}</div><div class="mg-note">${lv ? `Rank ${lv} / 50` : "Unranked (awaiting FaberH2 match telemetry)"}</div></div></div></div>`;
      }).join("")}</div>${renderAchPanel("faberh2")}` : ""}
      ${tab === "weapons" ? `<div class="mg-card mg-card-pad"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:10px;">Dual-Wield &amp; Precision Weapon Mastery</h3><div class="mg-grid-2">${m.weapons.map((w) => {
        const kills = Number(weapons[w] || 0);
        return `<div class="mg-sub"><div style="display:flex;justify-content:space-between;"><strong style="color:#fff;">${esc(w)}</strong><span style="font-family:var(--font-mono);color:${m.accent};">${kills.toLocaleString()} kills</span></div></div>`;
      }).join("")}</div></div>` : ""}
      ${tab === "campaign" ? `<div class="mg-card mg-card-pad mg-table-wrap"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:8px;">Halo 2 Campaign — All 14 Missions</h3><table class="mg-table"><thead><tr><th>#</th><th>MISSION</th><th>PAR TIME</th><th>BEST TIME</th></tr></thead><tbody>${m.missions.map((ms) => `<tr><td class="tabular">${String(ms.n).padStart(2, "0")}</td><td style="color:#fff;font-weight:600;">${esc(ms.name)}</td><td class="tabular" style="color:var(--text-dim);">${ms.par}</td><td class="tabular">${esc((stats.missions && stats.missions[ms.name]) || "—")}</td></tr>`).join("")}</tbody></table></div>` : ""}
      ${tab === "skulls" ? `<div class="mg-card mg-card-pad"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:10px;">14 Original Xbox Skulls</h3><div class="mg-grid-skulls">${m.skulls.map((s) => `<div class="mg-sub" style="text-align:center;"><strong style="color:#fff;font-size:0.82rem;">${esc(s)}</strong></div>`).join("")}</div></div>` : ""}
      ${tab === "ach" ? renderAchPanel("faberh2") : ""}
    </div>`;
  }

  function renderHubH3() {
    const m = DEFAULT_META.faberh3;
    const tab = mgState.subTab.faberh3;
    const stats = getProfile("faberh3").stats || {};
    const exp = Number(stats.exp || 0);
    const skill = Number(stats.highest_skill || 0);
    return `<div class="mg-wrap" style="--mg-accent:${m.accent};">
      ${renderHero("faberh3", `<div class="mg-hero-kpi"><div class="lbl">HIGHEST SKILL</div><div class="val" style="color:${m.accent};">${skill || "—"}</div></div><div class="mg-hero-kpi"><div class="lbl">MILITARY EXP</div><div class="val">${exp.toLocaleString()}</div></div>`)}
      <div class="mg-tabs">
        <button class="mg-tab ${tab === "service" ? "active" : ""}" data-sub-gid="faberh3" data-sub-tab="service">Service Record</button>
        <button class="mg-tab ${tab === "vidmasters" ? "active" : ""}" data-sub-gid="faberh3" data-sub-tab="vidmasters">Vidmasters &amp; Medals</button>
        <button class="mg-tab ${tab === "campaign" ? "active" : ""}" data-sub-gid="faberh3" data-sub-tab="campaign">Campaign (9) &amp; Skulls</button>
        <button class="mg-tab ${tab === "matches" ? "active" : ""}" data-sub-gid="faberh3" data-sub-tab="matches">Matches &amp; Leaderboard</button>
        <button class="mg-tab ${tab === "ach" ? "active" : ""}" data-sub-gid="faberh3" data-sub-tab="ach">Achievements (1,000G)</button>
      </div>
      ${tab === "matches" ? renderMatchesAndLeaderboard("faberh3", m.accent) : ""}
      ${tab === "service" ? renderAchPanel("faberh3") : ""}
      ${tab === "vidmasters" ? (() => {
        const vr = mgState.data.vidmaster_recon || { done: 0, total: 7, recon_unlocked: false, completed: [] };
        const compSet = new Set(vr.completed || []);
        const allVm = [
          { game: "faberh3", key: "h3_vid_annual", name: "Vidmaster: Annual", desc: "4P Ghost run on Halo (Legendary, Iron)" },
          { game: "faberh3", key: "h3_vid_lightswitch", name: "Vidmaster: Lightswitch", desc: "Earn 50 Halo 3 EXP" },
          { game: "faberh3", key: "h3_vid_brainpan", name: "Vidmaster: Brainpan", desc: "All Mythic map pack skulls (ODST Disc 2)" },
          { game: "faberh3", key: "h3_vid_seven", name: "Vidmaster: 7 on the 7th", desc: "Play on the 7th with 7+ EXP" },
          { game: "faberodst", key: "odst_vid_endure", name: "Vidmaster: Endure", desc: "Pass Set 4 in 4P Heroic Firefight" },
          { game: "faberodst", key: "odst_vid_deja_vu", name: "Vidmaster: Déjà Vu", desc: "4P Legendary Coastal Highway (Iron)" },
          { game: "faberodst", key: "odst_vid_classic", name: "Vidmaster: Classic", desc: "Solo Legendary mission, no shots/grenades" }
        ];
        return `<div class="mg-grid-2"><div class="mg-card mg-card-pad"><div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:10px;"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;">Road to Recon (7/7 Vidmasters)</h3><span class="mg-badge" style="border-color:${vr.recon_unlocked ? '#4ade80' : m.accent};color:${vr.recon_unlocked ? '#4ade80' : m.accent};">${vr.done} / ${vr.total} ${vr.recon_unlocked ? "RECON UNLOCKED" : "IN PROGRESS"}</span></div><div class="mg-bar" style="margin-bottom:10px;"><div style="width:${Math.round((vr.done/7)*100)}%;background:${vr.recon_unlocked ? '#22c55e' : m.accent};"></div></div><div style="display:flex;flex-direction:column;gap:8px;">${allVm.map((v) => {
          const done = compSet.has(v.key) || Boolean(stats.vidmasters && stats.vidmasters[v.key]);
          return `<div class="mg-sub" style="display:flex;justify-content:space-between;gap:10px;align-items:center;"><div><strong style="color:#fff;">${esc(v.name)}</strong> <span class="mg-badge">${v.game === "faberh3" ? "HALO 3" : "ODST"}</span><div class="mg-note">${esc(v.desc)}</div></div><span style="font-family:var(--font-mono);font-size:0.72rem;color:${done ? '#4ade80' : 'var(--text-muted)'};">${done ? "DONE" : "OPEN"}</span></div>`;
        }).join("")}</div></div>${(() => {
          const medalsMap = (stats.medals && typeof stats.medals === "object") ? stats.medals : {};
          const featured = new Set(m.medals);
          const extras = Object.entries(medalsMap)
            .filter(([k, v]) => !featured.has(k) && Number(v || 0) > 0)
            .sort((a, b) => Number(b[1] || 0) - Number(a[1] || 0));
          const totalM = Object.values(medalsMap).reduce((s, v) => s + Math.max(0, Number(v || 0)), 0);
          return `<div class="mg-card mg-card-pad"><div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:10px;"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;">Classic Halo 3 Medals</h3><span class="mg-badge" style="color:${m.accent};border-color:${m.accent};">${totalM.toLocaleString()} TOTAL</span></div><div class="mg-grid-4">${m.medals.map((md) => `<div class="mg-sub" style="text-align:center;"><div style="font-family:var(--font-mono);font-size:1.2rem;font-weight:700;color:${m.accent};">${Number(medalsMap[md] || 0).toLocaleString()}</div><div class="mg-note">${esc(md)}</div></div>`).join("")}${extras.map(([md, cnt]) => `<div class="mg-sub" style="text-align:center;"><div style="font-family:var(--font-mono);font-size:1.2rem;font-weight:700;color:${m.accent};">${Number(cnt || 0).toLocaleString()}</div><div class="mg-note">${esc(md)}</div></div>`).join("")}</div></div>`;
        })()}</div>`;
      })() : ""}
      ${tab === "campaign" ? `<div class="mg-grid-2"><div class="mg-card mg-card-pad mg-table-wrap"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:8px;">9 Campaign Missions — Meta-Score</h3><table class="mg-table"><thead><tr><th>#</th><th>MISSION</th><th>PAR</th><th>BEST</th></tr></thead><tbody>${m.missions.map((ms) => `<tr><td class="tabular">0${ms.n}</td><td style="color:#fff;font-weight:600;">${esc(ms.name)}</td><td class="tabular" style="color:var(--text-dim);">${ms.par.toLocaleString()}</td><td class="tabular">${esc((stats.missions && stats.missions[ms.name]) || "—")}</td></tr>`).join("")}</tbody></table></div><div class="mg-card mg-card-pad"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:10px;">13 Gold &amp; Silver Skulls</h3><div class="mg-grid-skulls">${m.skulls.map((s) => `<div class="mg-sub" style="display:flex;justify-content:space-between;"><strong style="color:#fff;font-size:0.78rem;">${esc(s.name)}</strong><span style="font-family:var(--font-mono);font-size:0.68rem;color:${s.tier === "Gold" ? m.accent : '#cbd5e1'};">${s.tier[0]}</span></div>`).join("")}</div></div></div>` : ""}
      ${tab === "ach" ? renderAchPanel("faberh3") : ""}
    </div>`;
  }

  function renderHubODST() {
    const m = DEFAULT_META.faberodst;
    const tab = mgState.subTab.faberodst;
    const stats = getProfile("faberodst").stats || {};
    const ffScores = stats.firefight_scores || {};
    const foundLogs = Array.isArray(stats.audio_logs) ? stats.audio_logs : [];
    const sel = mgState.selectedLog;
    return `<div class="mg-wrap" style="--mg-accent:${m.accent};">
      ${renderHero("faberodst", `<div class="mg-hero-kpi"><div class="lbl">AUDIO LOGS</div><div class="val">${foundLogs.length}<span style="font-size:0.78rem;color:var(--text-dim);"> / 30</span></div></div>`)}
      <div class="mg-tabs">
        <button class="mg-tab ${tab === "firefight" ? "active" : ""}" data-sub-gid="faberodst" data-sub-tab="firefight">Firefight Matrix (8 Maps)</button>
        <button class="mg-tab ${tab === "medals" ? "active" : ""}" data-sub-gid="faberodst" data-sub-tab="medals">ODST Medals</button>
        <button class="mg-tab ${tab === "logs" ? "active" : ""}" data-sub-gid="faberodst" data-sub-tab="logs">Audio Logs (30)</button>
        <button class="mg-tab ${tab === "streets" ? "active" : ""}" data-sub-gid="faberodst" data-sub-tab="streets">Mombasa Streets</button>
        <button class="mg-tab ${tab === "matches" ? "active" : ""}" data-sub-gid="faberodst" data-sub-tab="matches">Runs &amp; Leaderboard</button>
        <button class="mg-tab ${tab === "ach" ? "active" : ""}" data-sub-gid="faberodst" data-sub-tab="ach">Achievements (1,000G)</button>
      </div>
      ${tab === "matches" ? renderMatchesAndLeaderboard("faberodst", m.accent) : ""}
      ${tab === "medals" ? (() => {
        const featuredOdst = [
          "Headshot", "Grenade Stick", "Assassin", "Beat Down", "Splatter", "VISR Kill",
          "Killing Spree", "Double Kill", "Triple Kill", "Overkill", "Killtacular", "Hijacker"
        ];
        const medalsMap = (stats.medals && typeof stats.medals === "object") ? stats.medals : {};
        const featSet = new Set(featuredOdst);
        const extras = Object.entries(medalsMap)
          .filter(([k, v]) => !featSet.has(k) && Number(v || 0) > 0)
          .sort((a, b) => Number(b[1] || 0) - Number(a[1] || 0));
        const totalM = Object.values(medalsMap).reduce((s, v) => s + Math.max(0, Number(v || 0)), 0);
        return `<div class="mg-card mg-card-pad"><div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:10px;"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;">ODST Firefight &amp; Campaign Medals</h3><span class="mg-badge" style="color:${m.accent};border-color:${m.accent};">${totalM.toLocaleString()} TOTAL</span></div><div class="mg-grid-4">${featuredOdst.map((md) => `<div class="mg-sub" style="text-align:center;"><div style="font-family:var(--font-mono);font-size:1.2rem;font-weight:700;color:${m.accent};">${Number(medalsMap[md] || 0).toLocaleString()}</div><div class="mg-note">${esc(md)}</div></div>`).join("")}${extras.map(([md, cnt]) => `<div class="mg-sub" style="text-align:center;"><div style="font-family:var(--font-mono);font-size:1.2rem;font-weight:700;color:${m.accent};">${Number(cnt || 0).toLocaleString()}</div><div class="mg-note">${esc(md)}</div></div>`).join("")}</div></div>`;
      })() : ""}
      ${tab === "firefight" ? `<div class="mg-card mg-card-pad"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:10px;">Firefight 200,000-Point Career Matrix</h3><div class="mg-grid-2">${m.firefight_maps.map((mp) => {
        const sc = Number(ffScores[mp] || 0);
        const pct = Math.min(100, Math.round((sc / 200000) * 100));
        return `<div class="mg-sub"><div style="display:flex;justify-content:space-between;margin-bottom:4px;"><strong style="color:#fff;">${esc(mp)}</strong><span style="font-family:var(--font-mono);color:${sc >= 200000 ? '#4ade80' : m.accent};">${sc.toLocaleString()} / 200,000</span></div><div class="mg-bar"><div style="width:${pct}%;background:${sc >= 200000 ? '#22c55e' : m.accent};"></div></div></div>`;
      }).join("")}</div></div>${renderAchPanel("faberodst")}` : ""}
      ${tab === "logs" ? `<div class="mg-card mg-card-pad"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:10px;">Sadie's Story — 30 Audio Logs</h3><div class="mg-grid-logs">${m.audio_log_districts.map((dist, i) => {
        const n = i + 1;
        const found = foundLogs.includes(n);
        return `<button type="button" class="mg-log-btn ${found ? "found" : ""} ${n === sel ? "active" : ""}" data-odst-log="${n}">#${String(n).padStart(2, "0")}</button>`;
      }).join("")}</div><div class="mg-sub" style="margin-top:12px;"><strong style="color:${m.accent};">Log #${String(sel).padStart(2, "0")} &bull; ${esc(m.audio_log_districts[sel - 1])}</strong> — New Mombasa Superintendent terminal archive.</div></div>` : ""}
      ${tab === "streets" ? `<div class="mg-card mg-card-pad"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:10px;">Mombasa Streets &amp; Squad Missions</h3><div class="mg-grid-3">${m.missions.map((ms) => `<div class="mg-sub"><strong style="color:#fff;">${esc(ms)}</strong></div>`).join("")}</div></div>` : ""}
      ${tab === "ach" ? renderAchPanel("faberodst") : ""}
    </div>`;
  }

  function renderHubReach() {
    const m = DEFAULT_META.faberhr;
    const tab = mgState.subTab.faberhr;
    const stats = getProfile("faberhr").stats || {};
    const cr = Number(stats.credits || 0);
    const comms = stats.commendations || {};
    const pct = Math.min(100, Math.round((cr / 20000000) * 100));
    return `<div class="mg-wrap" style="--mg-accent:${m.accent};">
      ${renderHero("faberhr", `<div class="mg-hero-kpi"><div class="lbl">CREDITS (cR)</div><div class="val" style="color:${m.accent};">${cr.toLocaleString()}</div></div>`)}
      <div class="mg-tabs">
        <button class="mg-tab ${tab === "rank" ? "active" : ""}" data-sub-gid="faberhr" data-sub-tab="rank">Rank &amp; Credits (cR)</button>
        <button class="mg-tab ${tab === "comm" ? "active" : ""}" data-sub-gid="faberhr" data-sub-tab="comm">Commendations</button>
        <button class="mg-tab ${tab === "arena" ? "active" : ""}" data-sub-gid="faberhr" data-sub-tab="arena">Arena / Invasion / BTB</button>
        <button class="mg-tab ${tab === "ach" ? "active" : ""}" data-sub-gid="faberhr" data-sub-tab="ach">Achievements (1,000G)</button>
      </div>
      ${tab === "rank" ? `<div class="mg-card mg-card-pad"><div style="display:flex;justify-content:space-between;flex-wrap:wrap;gap:8px;margin-bottom:8px;"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;">Progression to Inheritor</h3><span style="font-family:var(--font-mono);color:${m.accent};">${cr.toLocaleString()} / 20,000,000 cR</span></div><div class="mg-bar" style="height:10px;"><div style="width:${pct}%;background:${m.accent};"></div></div></div>${renderAchPanel("faberhr")}` : ""}
      ${tab === "comm" ? `<div class="mg-card mg-card-pad"><h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:10px;">Commendations (Iron &rarr; Onyx)</h3><div class="mg-grid-2">${m.commendations.map((c) => {
        const val = Number(comms[c.key] || 0);
        const cp = Math.min(100, Math.round((val / c.max) * 100));
        return `<div class="mg-sub"><div style="display:flex;justify-content:space-between;margin-bottom:4px;"><strong style="color:#fff;">${esc(c.name)} <span class="mg-note">&bull; ${c.mode}</span></strong><span class="tabular" style="color:${m.accent};">${val.toLocaleString()} / ${c.max.toLocaleString()}</span></div><div class="mg-bar"><div style="width:${cp}%;background:${m.accent};"></div></div></div>`;
      }).join("")}</div></div>` : ""}
      ${tab === "arena" ? `<div class="mg-grid-2">${m.modes.map((md) => `<div class="mg-card mg-card-pad"><h3 style="font-family:var(--font-display);font-size:1.2rem;color:#fff;">${esc(md)}</h3><p class="mg-note" style="margin-top:4px;">Dedicated mode stats populate automatically from FaberHR telemetry.</p></div>`).join("")}</div>` : ""}
      ${tab === "ach" ? renderAchPanel("faberhr") : ""}
    </div>`;
  }

  function renderMatchesAndLeaderboard(gid, accent) {
    const cache = (mgState.extra = mgState.extra || {});
    const key = gid;
    if (!cache[key] && !cache[key + "_loading"]) {
      cache[key + "_loading"] = true;
      const sess = readSession();
      const pidQ = sess.playerId ? `&player_id=${encodeURIComponent(sess.playerId)}` : "";
      Promise.all([
        fetch(`/api/matches?game=${encodeURIComponent(gid)}${pidQ}&limit=15`).then((r) => r.json()).catch(() => ({ matches: [] })),
        fetch(`/api/stats?game=${encodeURIComponent(gid)}`).then((r) => r.json()).catch(() => ({ players: [] }))
      ]).then(([mj, lj]) => {
        cache[key] = { matches: mj.matches || [], players: (lj.players || []).slice(0, 20) };
        cache[key + "_loading"] = false;
        if (mgState.activeView === (gid === "faberh3" ? "hub_h3" : "hub_odst")) renderActiveHub(mgState.activeView);
      });
    }
    const d = cache[key] || { matches: [], players: [] };
    return `<div class="mg-grid-2">
      <div class="mg-card mg-card-pad mg-table-wrap">
        <h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:8px;">Recent Matches</h3>
        ${d.matches.length ? `<table class="mg-table"><thead><tr><th>MAP</th><th>MODE</th><th>SCORE</th><th>RESULT</th></tr></thead><tbody>
          ${d.matches.map((mt) => `<tr><td style="color:#fff;font-weight:600;">${esc(mt.map_name)}</td><td>${esc(mt.gametype || mt.mode)}</td><td class="tabular" style="color:${accent};">${Number(mt.score || 0).toLocaleString()}</td><td>${mt.par_met ? "PAR MET" : (mt.won ? "WIN" : "DONE")}</td></tr>`).join("")}
        </tbody></table>` : `<div class="mg-note">${cache[key + "_loading"] ? "Loading matches..." : "No matches synced yet. Finish a match in-game to populate!"}</div>`}
      </div>
      <div class="mg-card mg-card-pad mg-table-wrap">
        <h3 style="font-family:var(--font-display);font-size:1.3rem;color:#fff;margin-bottom:8px;">${gid === "faberh3" ? "Halo 3 Leaderboard (EXP)" : "ODST Firefight Leaderboard"}</h3>
        ${d.players.length ? `<table class="mg-table"><thead><tr><th>#</th><th>SPARTAN</th><th>${gid === "faberh3" ? "EXP" : "FF TOTAL"}</th><th>G</th></tr></thead><tbody>
          ${d.players.map((pl, idx) => {
            const gp = (pl.game_profiles && pl.game_profiles[gid]) || {};
            const val = gid === "faberh3" ? Number((gp.stats && gp.stats.exp) || 0) : Number((gp.stats && gp.stats.firefight_best_total) || 0);
            return `<tr><td class="tabular">${idx + 1}</td><td style="color:#fff;font-weight:600;">${esc(pl.gamertag || pl.player_id)}</td><td class="tabular" style="color:${accent};">${val.toLocaleString()}</td><td class="tabular">${Number(gp.gamerscore || 0)}G</td></tr>`;
          }).join("")}
        </tbody></table>` : `<div class="mg-note">${cache[key + "_loading"] ? "Loading leaderboard..." : "No leaderboard entries yet."}</div>`}
      </div>
    </div>`;
  }

  function renderArmorControls(gid) {
    const schema = mgState.data.armor_schemas[gid] || {};
    const cur = mgState.data.armor_loadouts[gid] || DEFAULT_ARMOR[gid];
    const vr = mgState.data.vidmaster_recon || { done: 0, total: 7, recon_unlocked: false };
    const entries = Object.entries(schema).length
      ? Object.entries(schema)
      : Object.entries(cur).map(([k, v]) => [k, [v]]);
    return `<div class="mg-grid-2">
      ${entries.map(([field, allowed]) => {
        const isColor = allowed.every((x) => typeof x === "string" && x.startsWith("#"));
        if (isColor) {
          return `<div class="mg-field"><label>${esc(field.toUpperCase())}</label><div class="mg-swatch-row">
            ${allowed.map((hex) => `<button type="button" class="mg-swatch ${cur[field] === hex ? "active" : ""}" data-mg-acolor="${esc(field)}" data-val="${esc(hex)}" style="background:${esc(hex)};" title="${esc(hex)}"></button>`).join("")}
          </div></div>`;
        }
        return `<div class="mg-field"><label>${esc(field.toUpperCase())}</label>
          <select data-mg-aselect="${esc(field)}">${allowed.map((opt) => {
            const lockedRecon = (gid === "faberh3" && opt === "Recon" && !vr.recon_unlocked);
            return `<option value="${esc(opt)}" ${cur[field] === opt ? "selected" : ""} ${lockedRecon ? "disabled" : ""}>${esc(opt)}${lockedRecon ? ` [Locked: ${vr.done}/7 Vidmasters]` : ""}</option>`;
          }).join("")}</select>
        </div>`;
      }).join("")}
    </div>`;
  }

  function renderHubLocker() {
    const sess = readSession();
    const id = mgState.data.global_identity;
    const gid = mgState.lockerGame;
    const m = DEFAULT_META[gid];
    const totalGs = GAME_ORDER.reduce((s, g) => s + Number(getProfile(g).gamerscore || 0), 0);
    return `<div class="mg-wrap" style="--mg-accent:${m.accent};">
      <div class="mg-card">
        <div class="mg-np-strip" style="background-image:url(${nameplateUrl(id.nameplate)});padding:20px 22px;display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:14px;border:none;border-radius:0;">
          <div style="display:flex;align-items:center;gap:14px;">
            <div style="width:68px;height:68px;border-radius:10px;overflow:hidden;border:2px solid rgba(255,255,255,0.45);flex-shrink:0;">${renderEmblemSVG(id, 68)}</div>
            <div>
              <span class="mg-badge" style="border-color:rgba(34,197,94,0.6);color:#4ade80;">GLOBAL IDENTITY &bull; SYNCED ACROSS ALL 5 GAMES</span>
              <div style="font-family:var(--font-display);font-size:1.85rem;font-weight:700;color:#fff;margin-top:4px;">[${esc(id.service_tag || "FABR")}] ${esc(sess.account ? (sess.account.profile_name || sess.account.username) : "Guest Spartan")}</div>
              <div class="mg-note" style="color:#e2e8f0;">Combined Suite Gamerscore: <strong style="color:var(--gold);">${totalGs.toLocaleString()} / 5,000G</strong></div>
            </div>
          </div>
          ${sess.token ? "" : `<span class="mg-badge" style="color:#f5b041;border-color:#f5b041;">Sign in to save changes</span>`}
        </div>
        <div class="mg-card-pad mg-grid-2">
          <div style="display:flex;flex-direction:column;gap:10px;">
            <h3 style="font-family:var(--font-display);font-size:1.15rem;color:#fff;">Global Nameplate (Real Assets)</h3>
            <div class="mg-np-picker">
              ${NAMEPLATE_CHOICES.map((np) => `<button type="button" class="mg-np-opt ${Number(id.nameplate) === np.id ? "active" : ""}" data-mg-np="${np.id}"><img src="${np.file}" alt="${esc(np.label)}" /><span>${esc(np.label)}</span></button>`).join("")}
            </div>
            <div class="mg-field" style="max-width:160px;">
              <label>SERVICE TAG (4 CHARS)</label>
              <input id="mgTagInput" maxlength="4" value="${esc(id.service_tag || "FABR")}" />
            </div>
          </div>
          <div style="display:flex;flex-direction:column;gap:10px;">
            <h3 style="font-family:var(--font-display);font-size:1.15rem;color:#fff;">Global Emblem &amp; Colors</h3>
            <div style="display:flex;gap:8px;flex-wrap:wrap;">
              ${EMBLEM_SHAPES.map((e) => `<button type="button" data-mg-emblem="${e.id}" title="${esc(e.label)}" style="width:48px;height:48px;border-radius:8px;overflow:hidden;padding:0;cursor:pointer;border:2px solid ${Number(id.emblem_fg) === e.id ? '#22c55e' : 'rgba(255,255,255,0.18)'};">${renderEmblemSVG({ ...id, emblem_fg: e.id }, 48)}</button>`).join("")}
            </div>
            <div class="mg-grid-3">
              <div class="mg-field"><label>PRIMARY</label><div class="mg-swatch-row">${[0, 1, 2, 3, 4, 5].map((ci) => `<button type="button" class="mg-swatch ${Number(id.emblem_c1) === ci ? "active" : ""}" data-mg-ec="emblem_c1" data-val="${ci}" style="background:${EMBLEM_COLORS[ci]};"></button>`).join("")}</div></div>
              <div class="mg-field"><label>SECONDARY</label><div class="mg-swatch-row">${[0, 1, 2, 3, 5, 7].map((ci) => `<button type="button" class="mg-swatch ${Number(id.emblem_c2) === ci ? "active" : ""}" data-mg-ec="emblem_c2" data-val="${ci}" style="background:${EMBLEM_COLORS[ci]};"></button>`).join("")}</div></div>
              <div class="mg-field"><label>BG</label><div class="mg-swatch-row">${[10, 15, 16, 17, 0, 8].map((ci) => `<button type="button" class="mg-swatch ${Number(id.emblem_c3) === ci ? "active" : ""}" data-mg-ec="emblem_c3" data-val="${ci}" style="background:${EMBLEM_COLORS[ci]};"></button>`).join("")}</div></div>
            </div>
            <div style="display:flex;justify-content:flex-end;">
              <button type="button" class="mg-btn primary" id="mgSaveGlobalBtn" style="--mg-accent:#22c55e;">Save Global Nameplate &amp; Emblem</button>
            </div>
          </div>
        </div>
      </div>

      <div class="mg-card mg-card-pad" style="display:flex;flex-direction:column;gap:14px;">
        <div style="display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:8px;">
          <h2 style="font-family:var(--font-display);font-size:1.45rem;color:#fff;">Per-Game Character Customization</h2>
          <span class="mg-badge" style="color:var(--gold);border-color:rgba(245,176,65,0.45);">PER-GAME ONLY &mdash; DOES NOT OVERWRITE OTHER TITLES</span>
        </div>
        <div class="mg-tabs">
          ${GAME_ORDER.map((x) => `<button type="button" class="mg-tab ${gid === x ? "active" : ""}" style="--mg-accent:${DEFAULT_META[x].accent};" data-mg-lg="${x}">${esc(DEFAULT_META[x].name)}</button>`).join("")}
        </div>
        <div class="mg-locker-grid">
          <div class="mg-sub" style="border-color:rgba(${m.rgb},0.4);display:flex;flex-direction:column;gap:14px;">
            <div style="font-family:var(--font-display);font-size:1.2rem;font-weight:700;color:${m.accent};">${esc(m.full_name)} Loadout</div>
            ${renderArmorControls(gid)}
            <div style="display:flex;justify-content:flex-end;">
              <button type="button" class="mg-btn primary" id="mgSaveArmorBtn">Save ${esc(m.name)} Loadout</button>
            </div>
          </div>
          <div class="mg-sub" style="border-color:rgba(${m.rgb},0.4);display:flex;flex-direction:column;gap:10px;">
            <div class="mg-np-strip" style="background-image:url(${nameplateUrl(id.nameplate)});padding:8px 10px;display:flex;align-items:center;gap:8px;">
              <div style="width:32px;height:32px;border-radius:6px;overflow:hidden;border:1px solid rgba(255,255,255,0.35);">${renderEmblemSVG(id, 32)}</div>
              <div style="font-family:var(--font-mono);font-size:0.72rem;color:#fff;">[${esc(id.service_tag || "FABR")}] &bull; ${esc(m.name)}</div>
            </div>
            ${renderArmorSVG(gid)}
            <div style="display:flex;flex-direction:column;gap:3px;">
              ${Object.entries(mgState.data.armor_loadouts[gid] || {}).map(([k, v]) => `<div style="display:flex;justify-content:space-between;font-size:0.76rem;border-bottom:1px solid rgba(255,255,255,0.06);padding:3px 0;"><span style="color:var(--text-muted);font-family:var(--font-mono);">${esc(k.toUpperCase())}</span><span style="color:#fff;">${esc(v)}</span></div>`).join("")}
            </div>
          </div>
        </div>
      </div>
    </div>`;
  }

  async function saveGlobalIdentity() {
    const sess = readSession();
    if (!sess.token || !sess.playerId) return toast("Sign in first to save your global Nameplate & Emblem.", true);
    try {
      const res = await fetch("/api/game_hubs", {
        method: "POST",
        headers: { "Content-Type": "application/json", Authorization: `Bearer ${sess.token}` },
        body: JSON.stringify({ action: "save_global_identity", player_id: sess.playerId, identity: mgState.data.global_identity })
      });
      const json = await res.json();
      if (!res.ok || !json.ok) return toast(json.error || "Failed to save global identity.", true);
      mgState.data.global_identity = json.global_identity;
      toast("Global Nameplate & Emblem synced across all 5 games.");
      renderActiveHub("hub_locker");
    } catch (_) {
      toast("Network error saving global identity.", true);
    }
  }

  async function saveGameArmor(gid) {
    const sess = readSession();
    if (!sess.token || !sess.playerId) return toast("Sign in first to save your per-game armor loadout.", true);
    try {
      const res = await fetch("/api/game_hubs", {
        method: "POST",
        headers: { "Content-Type": "application/json", Authorization: `Bearer ${sess.token}` },
        body: JSON.stringify({ action: "save_game_armor", player_id: sess.playerId, game_id: gid, armor: mgState.data.armor_loadouts[gid] })
      });
      const json = await res.json();
      if (!res.ok || !json.ok) return toast(json.error || "Failed to save armor loadout.", true);
      mgState.data.armor_loadouts[gid] = json.armor;
      toast(`Saved ${DEFAULT_META[gid].name} armor loadout (other games untouched).`);
      renderActiveHub("hub_locker");
    } catch (_) {
      toast("Network error saving armor loadout.", true);
    }
  }

  function bindHubEvents(container) {
    container.querySelectorAll("[data-mg-jump]").forEach((b) => { b.onclick = () => jumpToView(b.getAttribute("data-mg-jump")); });
    container.querySelectorAll("[data-sub-gid]").forEach((b) => {
      b.onclick = () => { mgState.subTab[b.getAttribute("data-sub-gid")] = b.getAttribute("data-sub-tab"); renderActiveHub(mgState.activeView); };
    });
    container.querySelectorAll("[data-ach-gid]").forEach((b) => {
      b.onclick = () => { mgState.achFilter[b.getAttribute("data-ach-gid")] = b.getAttribute("data-ach-cat"); renderActiveHub(mgState.activeView); };
    });
    container.querySelectorAll("[data-odst-log]").forEach((b) => {
      b.onclick = () => { mgState.selectedLog = Number(b.getAttribute("data-odst-log")); renderActiveHub("hub_odst"); };
    });
    container.querySelectorAll("[data-mg-np]").forEach((b) => {
      b.onclick = () => { mgState.data.global_identity.nameplate = Number(b.getAttribute("data-mg-np")); renderActiveHub("hub_locker"); };
    });
    container.querySelectorAll("[data-mg-emblem]").forEach((b) => {
      b.onclick = () => { mgState.data.global_identity.emblem_fg = Number(b.getAttribute("data-mg-emblem")); renderActiveHub("hub_locker"); };
    });
    container.querySelectorAll("[data-mg-ec]").forEach((b) => {
      b.onclick = () => { mgState.data.global_identity[b.getAttribute("data-mg-ec")] = Number(b.getAttribute("data-val")); renderActiveHub("hub_locker"); };
    });
    const tagIn = container.querySelector("#mgTagInput");
    if (tagIn) {
      tagIn.oninput = () => { mgState.data.global_identity.service_tag = tagIn.value.toUpperCase().replace(/[^A-Z0-9]/g, "").slice(0, 4); };
    }
    container.querySelectorAll("[data-mg-lg]").forEach((b) => {
      b.onclick = () => { mgState.lockerGame = b.getAttribute("data-mg-lg"); renderActiveHub("hub_locker"); };
    });
    container.querySelectorAll("[data-mg-aselect]").forEach((sel) => {
      sel.onchange = () => { mgState.data.armor_loadouts[mgState.lockerGame][sel.getAttribute("data-mg-aselect")] = sel.value; renderActiveHub("hub_locker"); };
    });
    container.querySelectorAll("[data-mg-acolor]").forEach((b) => {
      b.onclick = () => { mgState.data.armor_loadouts[mgState.lockerGame][b.getAttribute("data-mg-acolor")] = b.getAttribute("data-val"); renderActiveHub("hub_locker"); };
    });
    container.querySelector("#mgSaveGlobalBtn")?.addEventListener("click", saveGlobalIdentity);
    container.querySelector("#mgSaveArmorBtn")?.addEventListener("click", () => saveGameArmor(mgState.lockerGame));
  }

  function renderActiveHub(viewName) {
    const idMap = {
      hub_ce: "viewHubCE",
      hub_h2: "viewHubH2",
      hub_h3: "viewHubH3",
      hub_odst: "viewHubODST",
      hub_reach: "viewHubReach",
      hub_locker: "viewHubLocker"
    };
    const el = document.getElementById(idMap[viewName]);
    if (!el) return;
    if (viewName === "hub_ce") el.innerHTML = renderHubCE();
    else if (viewName === "hub_h2") el.innerHTML = renderHubH2();
    else if (viewName === "hub_h3") el.innerHTML = renderHubH3();
    else if (viewName === "hub_odst") el.innerHTML = renderHubODST();
    else if (viewName === "hub_reach") el.innerHTML = renderHubReach();
    else if (viewName === "hub_locker") el.innerHTML = renderHubLocker();
    bindHubEvents(el);
  }

  window.FaberMultiGameHubs = {
    onViewChange(viewName) {
      mgState.activeView = viewName;
      if (viewName === "home") {
        renderHomeStrip();
        if (!mgState.loaded) loadHubData();
      } else if (viewName === "hub_locker" || VIEW_TO_GAME[viewName]) {
        renderActiveHub(viewName);
        if (!mgState.loaded) loadHubData();
      }
    },
    reload() {
      mgState.loaded = false;
      loadHubData();
    }
  };

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", () => { renderHomeStrip(); loadHubData(); });
  } else {
    renderHomeStrip();
    loadHubData();
  }
})();
