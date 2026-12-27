/**
 * HaloStats.cc — OpenCE : Faber Service Record, 1,000G Achievements,
 * Multi-Device 6-Digit Account Linking & Leaderboards Client
 */

const MEDAL_DEFINITIONS = [
  // Multikills (0..8)
  { idx: 0, name: "Double Kill", abbr: "2X", cat: "multikill" },
  { idx: 1, name: "Triple Kill", abbr: "3X", cat: "multikill" },
  { idx: 2, name: "Overkill", abbr: "4X", cat: "multikill" },
  { idx: 3, name: "Killtacular", abbr: "5X", cat: "multikill" },
  { idx: 4, name: "Killtrocity", abbr: "6X", cat: "multikill" },
  { idx: 5, name: "Killimanjaro", abbr: "7X", cat: "multikill" },
  { idx: 6, name: "Killtastrophe", abbr: "8X", cat: "multikill" },
  { idx: 7, name: "Killpocalypse", abbr: "9X", cat: "multikill" },
  { idx: 8, name: "Killionaire", abbr: "10X", cat: "multikill" },
  // Killing Sprees (9..16)
  { idx: 9, name: "Killing Spree", abbr: "5K", cat: "spree" },
  { idx: 10, name: "Killing Frenzy", abbr: "10K", cat: "spree" },
  { idx: 11, name: "Running Riot", abbr: "15K", cat: "spree" },
  { idx: 12, name: "Rampage", abbr: "20K", cat: "spree" },
  { idx: 13, name: "Untouchable", abbr: "25K", cat: "spree" },
  { idx: 14, name: "Invincible", abbr: "30K", cat: "spree" },
  { idx: 15, name: "Inconceivable", abbr: "35K", cat: "spree" },
  { idx: 16, name: "Unfrigginbelievable", abbr: "40K", cat: "spree" },
  // Weapon & Vehicle Sprees (17..23)
  { idx: 17, name: "Shotgun Spree", abbr: "SG", cat: "weapon" },
  { idx: 18, name: "Open Season", abbr: "OS", cat: "weapon" },
  { idx: 19, name: "Sniper Spree", abbr: "SR", cat: "weapon" },
  { idx: 20, name: "Sharpshooter", abbr: "SS", cat: "weapon" },
  { idx: 21, name: "Splatter Spree", abbr: "SP", cat: "weapon" },
  { idx: 22, name: "Vehicular Manslaughter", abbr: "VM", cat: "weapon" },
  { idx: 23, name: "Stick Spree", abbr: "ST", cat: "weapon" },
  // Style & Tactical Medals (24..37)
  { idx: 24, name: "Beat Down", abbr: "BD", cat: "style" },
  { idx: 25, name: "Assassin", abbr: "AS", cat: "style" },
  { idx: 26, name: "Headshot", abbr: "HS", cat: "style" },
  { idx: 27, name: "Sniper Kill", abbr: "SK", cat: "style" },
  { idx: 28, name: "Grenade Stick", abbr: "GS", cat: "style" },
  { idx: 29, name: "Splatter", abbr: "SL", cat: "style" },
  { idx: 30, name: "Incineration", abbr: "IN", cat: "style" },
  { idx: 31, name: "From the Grave", abbr: "FG", cat: "style" },
  { idx: 32, name: "Close Call", abbr: "CC", cat: "style" },
  { idx: 33, name: "First Strike", abbr: "FS", cat: "style" },
  { idx: 34, name: "Revenge", abbr: "RV", cat: "style" },
  { idx: 35, name: "Avenger", abbr: "AV", cat: "style" },
  { idx: 36, name: "Wheelman", abbr: "WM", cat: "style" },
  { idx: 37, name: "Perfection", abbr: "PF", cat: "style" }
];

/**
 * 39 Career Achievements totaling exactly 1,000 Gamerscore (1000G)
 * Matches s_achievement_defs in port/linux/game/firefight_stats.c
 */
const ACHIEVEMENT_DEFINITIONS = [
  // A. Campaign Mission Completions (10 x 10G = 100G)
  { idx: 0, key: "camp_a10", title: "Pillar of Autumn", desc: "Finish Campaign Level A10 (The Pillar of Autumn)", points: 10, cat: "campaign" },
  { idx: 1, key: "camp_a30", title: "Halo", desc: "Finish Campaign Level A30 (Halo)", points: 10, cat: "campaign" },
  { idx: 2, key: "camp_a50", title: "Truth & Reconciliation", desc: "Finish Campaign Level A50 (Truth and Reconciliation)", points: 10, cat: "campaign" },
  { idx: 3, key: "camp_b30", title: "The Silent Cartographer", desc: "Finish Campaign Level B30 (The Silent Cartographer)", points: 10, cat: "campaign" },
  { idx: 4, key: "camp_b40", title: "Assault on the Control Room", desc: "Finish Campaign Level B40 (Assault on the Control Room)", points: 10, cat: "campaign" },
  { idx: 5, key: "camp_c10", title: "343 Guilty Spark", desc: "Finish Campaign Level C10 (343 Guilty Spark)", points: 10, cat: "campaign" },
  { idx: 6, key: "camp_c20", title: "The Library", desc: "Finish Campaign Level C20 (The Library)", points: 10, cat: "campaign" },
  { idx: 7, key: "camp_c40", title: "Two Betrayals", desc: "Finish Campaign Level C40 (Two Betrayals)", points: 10, cat: "campaign" },
  { idx: 8, key: "camp_d20", title: "Keyes", desc: "Finish Campaign Level D20 (Keyes)", points: 10, cat: "campaign" },
  { idx: 9, key: "camp_d40", title: "The Maw", desc: "Finish Campaign Level D40 (The Maw)", points: 10, cat: "campaign" },

  // B. Single-Level Difficulty Milestones (10 + 15 + 25 = 50G)
  { idx: 10, key: "lvl_normal", title: "Level: Normal", desc: "Complete any Campaign mission on Normal difficulty", points: 10, cat: "difficulty" },
  { idx: 11, key: "lvl_heroic", title: "Level: Heroic", desc: "Complete any Campaign mission on Heroic difficulty", points: 15, cat: "difficulty" },
  { idx: 12, key: "lvl_legendary", title: "Level: Legendary", desc: "Complete any Campaign mission on Legendary difficulty", points: 25, cat: "difficulty" },

  // C. Full Campaign Completion Milestones (40 + 50 + 75 + 125 = 290G)
  { idx: 13, key: "camp_complete", title: "Finish Campaign", desc: "Complete all 10 Campaign missions on any difficulty", points: 40, cat: "difficulty" },
  { idx: 14, key: "camp_normal", title: "Campaign: Normal", desc: "Complete all 10 Campaign missions on Normal difficulty", points: 50, cat: "difficulty" },
  { idx: 15, key: "camp_heroic", title: "Campaign: Heroic", desc: "Complete all 10 Campaign missions on Heroic difficulty", points: 75, cat: "difficulty" },
  { idx: 16, key: "camp_legendary", title: "Campaign: Legendary", desc: "Complete all 10 Campaign missions on Legendary difficulty", points: 125, cat: "difficulty" },

  // D. Firefight Set Completion Milestones (30 + 10 x 25 = 280G)
  { idx: 17, key: "ff_first_set", title: "Firefight: 1st Set", desc: "Complete 1 full Firefight Set (5 Rounds / 15 Waves)", points: 30, cat: "firefight" },
  { idx: 18, key: "ff_set_a10", title: "FF Set: Pillar of Autumn", desc: "Complete 1 full Firefight Set on Level A10", points: 25, cat: "firefight" },
  { idx: 19, key: "ff_set_a30", title: "FF Set: Halo", desc: "Complete 1 full Firefight Set on Level A30", points: 25, cat: "firefight" },
  { idx: 20, key: "ff_set_a50", title: "FF Set: Truth & Recon", desc: "Complete 1 full Firefight Set on Level A50", points: 25, cat: "firefight" },
  { idx: 21, key: "ff_set_b30", title: "FF Set: Silent Cartographer", desc: "Complete 1 full Firefight Set on Level B30", points: 25, cat: "firefight" },
  { idx: 22, key: "ff_set_b40", title: "FF Set: Control Room", desc: "Complete 1 full Firefight Set on Level B40", points: 25, cat: "firefight" },
  { idx: 23, key: "ff_set_c10", title: "FF Set: 343 Guilty Spark", desc: "Complete 1 full Firefight Set on Level C10", points: 25, cat: "firefight" },
  { idx: 24, key: "ff_set_c20", title: "FF Set: The Library", desc: "Complete 1 full Firefight Set on Level C20", points: 25, cat: "firefight" },
  { idx: 25, key: "ff_set_c40", title: "FF Set: Two Betrayals", desc: "Complete 1 full Firefight Set on Level C40", points: 25, cat: "firefight" },
  { idx: 26, key: "ff_set_d20", title: "FF Set: Keyes", desc: "Complete 1 full Firefight Set on Level D20", points: 25, cat: "firefight" },
  { idx: 27, key: "ff_set_d40", title: "FF Set: The Maw", desc: "Complete 1 full Firefight Set on Level D40", points: 25, cat: "firefight" },

  // E. Hidden Legendary Skulls & Elite Skull-Carrier (10 x 25 + 30 = 280G)
  { idx: 28, key: "skull_iron", title: "Skull: Iron", desc: "Claim the hidden Iron Skull on Level A10 (Legendary)", points: 25, cat: "skulls" },
  { idx: 29, key: "skull_mythic", title: "Skull: Mythic", desc: "Claim the hidden Mythic Skull on Level A30 (Legendary)", points: 25, cat: "skulls" },
  { idx: 30, key: "skull_boom", title: "Skull: Boom", desc: "Claim the hidden Boom Skull on Level A50 (Legendary)", points: 25, cat: "skulls" },
  { idx: 31, key: "skull_bandanna", title: "Skull: Bandanna", desc: "Claim the hidden Bandanna Skull on Level B30 (Legendary)", points: 25, cat: "skulls" },
  { idx: 32, key: "skull_fog", title: "Skull: Fog", desc: "Claim the hidden Fog Skull on Level B40 (Legendary)", points: 25, cat: "skulls" },
  { idx: 33, key: "skull_famine", title: "Skull: Famine", desc: "Claim the hidden Famine Skull on Level C10 (Legendary)", points: 25, cat: "skulls" },
  { idx: 34, key: "skull_black_eye", title: "Skull: Black Eye", desc: "Claim the hidden Black Eye Skull on Level C20 (Legendary)", points: 25, cat: "skulls" },
  { idx: 35, key: "skull_eye_patch", title: "Skull: Eye Patch", desc: "Claim the hidden Eye Patch Skull on Level C40 (Legendary)", points: 25, cat: "skulls" },
  { idx: 36, key: "skull_recession", title: "Skull: Recession", desc: "Claim the hidden Recession Skull on Level D20 (Legendary)", points: 25, cat: "skulls" },
  { idx: 37, key: "skull_malfunction", title: "Skull: Malfunction", desc: "Claim the hidden Malfunction Skull on Level D40 (Legendary)", points: 25, cat: "skulls" },
  { idx: 38, key: "skull_elite_hunter", title: "Skull: Elite Drop", desc: "Slay a random Campaign Elite Skull-Carrier & claim its Skull", points: 30, cat: "skulls" }
];

const MODE_META = {
  firefight: {
    eyebrow: "FABERCE TELEMETRY NETWORK // SURVIVAL STANDINGS",
    title: "FIREFIGHT GLOBAL LEADERBOARDS",
    desc: "Ranked by Career Score, 1,000G Achievement Score, MCC Rank, Sets Completed, Waves Cleared, Boss Kills, and Per-Map Survival Records."
  },
  campaign: {
    eyebrow: "FABERCE TELEMETRY NETWORK // SOLO & CO-OP SCORING",
    title: "CAMPAIGN SCORING & SPEEDRUN STANDINGS",
    desc: "Competitive MCC-style Campaign mission scoring with difficulty & Skull multipliers, Legendary clearances, and 1,000G Achievement tracking."
  },
  multiplayer: {
    eyebrow: "FABERCE TELEMETRY NETWORK // SOCIAL ARENA COMBAT",
    title: "SOCIAL MULTIPLAYER & PER-GAMETYPE STANDINGS",
    desc: "Filter Social MP records across Slayer, CTF, Oddball, King of the Hill, Race, SWAT, Infection, and Gun Game playlists."
  },
  custom: {
    eyebrow: "FABERCE TELEMETRY NETWORK // MODIFIED & CUSTOM LOBBIES",
    title: "CUSTOM & MODDED GAMETYPE STANDINGS",
    desc: "Track custom variants, Forge sessions, and modified Social matches (Infinite Grenades, Custom Loadouts, Health Multipliers & more)."
  },
  ranked: {
    eyebrow: "FABERCE TELEMETRY NETWORK // HALO 3 RANKED INSIGNIA",
    title: "RANKED ARENA & HARDCORE STANDINGS",
    desc: "Halo 3 UNSC Ranked Progression from Recruit (0 pts) to 4-Star General (100 pts) — Peer-Attested & HMAC-Verified."
  },
  challenges: {
    eyebrow: "FABERCE CHALLENGE DECK // 96 UNIQUE CHALLENGES",
    title: "ROTATING DAILY & WEEKLY CHALLENGES",
    desc: "Non-repeating 4-period deck cycling through 96 Campaign, Firefight, and Multiplayer challenges — synced live with your Service Record."
  },
  social: {
    eyebrow: "FABERCE SOCIAL NETWORK // SYNCED WITH IN-GAME [Alt+F1] & [T]",
    title: "SPARTAN FRIENDS & GLOBAL COMMS",
    desc: "Add friends by Friend Code, track live Halo CE/Firefight presence, chat in Global/DM channels across in-game and web, and inspect full dossiers."
  },
  events: {
    eyebrow: "FABERCE SEASONAL OPERATIONS // HALOSTATS.CC ADMIN LIVE CONTROL",
    title: "LIMITED-TIME SEASONAL EVENTS",
    desc: "Unlock seasonal nameplates during UTC event windows or admin-activated live overrides. Offline play validates deterministic UTC dates cleanly."
  },
  packs: {
    eyebrow: "SHAREDFORGE ASSET PACKS // GITHUB RELEASES UP TO 2 GB",
    title: "COMMUNITY .OFPACK WORKSHOP & REVIEW QUEUE",
    desc: "Browse SHA-256 verified SharedForge .ofpack asset libraries, subscribe cleanly inside FaberSuite, or submit your GitHub Release pack for review."
  }
};

const MP_GAMETYPES = [
  { key: "slayer", label: "Slayer" },
  { key: "ctf", label: "Capture the Flag" },
  { key: "oddball", label: "Oddball" },
  { key: "koth", label: "King of the Hill" },
  { key: "race", label: "Race" },
  { key: "swat", label: "SWAT" },
  { key: "infection", label: "Infection" },
  { key: "gun_game", label: "Gun Game" }
];

const CHALLENGE_POOL = [
  // Campaign Daily (0..15)
  { id: 0, cat: 0, period: 0, title: "Pillar to Post", desc: "Kill 50 enemies in Campaign missions", target: 50, xp: 2500 },
  { id: 1, cat: 0, period: 0, title: "Precision Instrument", desc: "Kill 20 enemies with headshots in Campaign", target: 20, xp: 2500 },
  { id: 2, cat: 0, period: 0, title: "Up Close & Personal", desc: "Kill 15 enemies with melee attacks in Campaign", target: 15, xp: 2500 },
  { id: 3, cat: 0, period: 0, title: "Pineapple Express", desc: "Kill 10 enemies with grenades in Campaign", target: 10, xp: 2500 },
  { id: 4, cat: 0, period: 0, title: "Mission Accomplished", desc: "Complete 1 Campaign mission", target: 1, xp: 4000 },
  { id: 5, cat: 0, period: 0, title: "Heroic Valor", desc: "Complete a Campaign mission on Heroic or higher", target: 1, xp: 5000 },
  { id: 6, cat: 0, period: 0, title: "Combat Scorer", desc: "Earn 15,000 points in Campaign scoring", target: 15000, xp: 3500 },
  { id: 7, cat: 0, period: 0, title: "Big Game Hunter", desc: "Kill 10 Elites or Hunters in Campaign", target: 10, xp: 3000 },
  { id: 8, cat: 0, period: 0, title: "Silent Sweep", desc: "Get 25 close-quarters melee/grenade kills in Campaign", target: 25, xp: 3000 },
  { id: 9, cat: 0, period: 0, title: "Ring Recon", desc: "Kill 90 Covenant or Flood foes in Campaign", target: 90, xp: 3500 },
  { id: 10, cat: 0, period: 0, title: "Surgical Strike", desc: "Score 35 headshot kills in Campaign", target: 35, xp: 3500 },
  { id: 11, cat: 0, period: 0, title: "Plasma Punch", desc: "Score 25 melee kills in Campaign missions", target: 25, xp: 3000 },
  { id: 12, cat: 0, period: 0, title: "Bombardier", desc: "Score 18 grenade kills in Campaign missions", target: 18, xp: 3000 },
  { id: 13, cat: 0, period: 0, title: "Mythic Challenger", desc: "Complete a Campaign mission on Legendary", target: 1, xp: 6500 },
  { id: 14, cat: 0, period: 0, title: "Score Surge", desc: "Earn 30,000 points in Campaign scoring", target: 30000, xp: 4500 },
  { id: 15, cat: 0, period: 0, title: "Zealot Slayer", desc: "Eliminate 18 Elites, Hunters, or Heavy foes in Campaign", target: 18, xp: 4000 },
  // Campaign Weekly (16..31)
  { id: 16, cat: 0, period: 1, title: "Covenant Bane", desc: "Kill 300 enemies across Campaign missions", target: 300, xp: 12000 },
  { id: 17, cat: 0, period: 1, title: "Campaign Veteran", desc: "Complete 3 Campaign missions", target: 3, xp: 15000 },
  { id: 18, cat: 0, period: 1, title: "Legendary Conqueror", desc: "Complete a Campaign mission on Legendary", target: 1, xp: 20000 },
  { id: 19, cat: 0, period: 1, title: "Deadeye Sharpshooter", desc: "Score 100 headshot kills in Campaign", target: 100, xp: 12500 },
  { id: 20, cat: 0, period: 1, title: "High Roller", desc: "Earn 75,000 total Campaign score points", target: 75000, xp: 15000 },
  { id: 21, cat: 0, period: 1, title: "Close Quarters Master", desc: "Get 50 melee or grenade kills in Campaign", target: 50, xp: 10000 },
  { id: 22, cat: 0, period: 1, title: "Heroic Tour", desc: "Complete 2 Heroic or higher Campaign missions", target: 2, xp: 16000 },
  { id: 23, cat: 0, period: 1, title: "Demon's Fury", desc: "Eliminate 600 enemies across Campaign missions", target: 600, xp: 18000 },
  { id: 24, cat: 0, period: 1, title: "Skull Cracker", desc: "Land 75 melee kills in Campaign", target: 75, xp: 13000 },
  { id: 25, cat: 0, period: 1, title: "Demolition Expert", desc: "Score 60 grenade kills in Campaign", target: 60, xp: 13000 },
  { id: 26, cat: 0, period: 1, title: "Titan Toppler", desc: "Defeat 60 Elites or Hunters in Campaign", target: 60, xp: 15000 },
  { id: 27, cat: 0, period: 1, title: "Cartographer's Run", desc: "Complete 5 Campaign missions this week", target: 5, xp: 22000 },
  { id: 28, cat: 0, period: 1, title: "Ring Score Legend", desc: "Earn 150,000 points in Campaign scoring", target: 150000, xp: 20000 },
  { id: 29, cat: 0, period: 1, title: "Eagle Eye", desc: "Score 175 headshot kills in Campaign", target: 175, xp: 16500 },
  { id: 30, cat: 0, period: 1, title: "Reclaimer Gauntlet", desc: "Complete 2 Legendary Campaign missions", target: 2, xp: 25000 },
  { id: 31, cat: 0, period: 1, title: "CQB Blitz", desc: "Get 90 melee or grenade kills in Campaign", target: 90, xp: 14500 },
  // Firefight Daily (32..47)
  { id: 32, cat: 1, period: 0, title: "Hold the Line", desc: "Kill 75 enemies in Firefight", target: 75, xp: 3000 },
  { id: 33, cat: 1, period: 0, title: "Wave Breaker", desc: "Clear 5 waves in Firefight", target: 5, xp: 3500 },
  { id: 34, cat: 1, period: 0, title: "Pop Goes the Grunt", desc: "Score 25 headshot kills in Firefight", target: 25, xp: 3000 },
  { id: 35, cat: 1, period: 0, title: "Heavy Ordnance", desc: "Kill 10 Boss or Heavy enemies in Firefight", target: 10, xp: 4000 },
  { id: 36, cat: 1, period: 0, title: "Brawler", desc: "Kill 15 enemies with melee in Firefight", target: 15, xp: 2500 },
  { id: 37, cat: 1, period: 0, title: "Set Survivor", desc: "Complete 1 full Set in Firefight", target: 1, xp: 6000 },
  { id: 38, cat: 1, period: 0, title: "Score Attack", desc: "Earn 20,000 points in Firefight", target: 20000, xp: 3500 },
  { id: 39, cat: 1, period: 0, title: "Frag Out", desc: "Kill 15 enemies with grenades in Firefight", target: 15, xp: 3000 },
  { id: 40, cat: 1, period: 0, title: "Shock Trooper", desc: "Get 30 melee/grenade kills in Firefight", target: 30, xp: 3500 },
  { id: 41, cat: 1, period: 0, title: "Drop Pod Veteran", desc: "Clear 9 waves in Firefight", target: 9, xp: 4500 },
  { id: 42, cat: 1, period: 0, title: "HVT Sweeper", desc: "Kill 16 Boss or Heavy enemies in Firefight", target: 16, xp: 4800 },
  { id: 43, cat: 1, period: 0, title: "Firefight Surge", desc: "Kill 120 enemies in Firefight", target: 120, xp: 4000 },
  { id: 44, cat: 1, period: 0, title: "Marksman Rhythm", desc: "Score 45 headshot kills in Firefight", target: 45, xp: 4200 },
  { id: 45, cat: 1, period: 0, title: "Points Rain", desc: "Earn 40,000 points in Firefight", target: 40000, xp: 4800 },
  { id: 46, cat: 1, period: 0, title: "Sticky Defense", desc: "Kill 22 enemies with grenades in Firefight", target: 22, xp: 3600 },
  { id: 47, cat: 1, period: 0, title: "Iron Knuckles", desc: "Kill 25 enemies with melee in Firefight", target: 25, xp: 3600 },
  // Firefight Weekly (48..63)
  { id: 48, cat: 1, period: 1, title: "ODST Endurance", desc: "Complete 3 full Sets in Firefight", target: 3, xp: 18000 },
  { id: 49, cat: 1, period: 1, title: "Exterminator", desc: "Kill 500 enemies in Firefight", target: 500, xp: 15000 },
  { id: 50, cat: 1, period: 1, title: "Wave Crusher", desc: "Clear 30 waves in Firefight", target: 30, xp: 15000 },
  { id: 51, cat: 1, period: 1, title: "Boss Slayer", desc: "Kill 50 Boss or Heavy enemies in Firefight", target: 50, xp: 16000 },
  { id: 52, cat: 1, period: 1, title: "Firefight Millionaire", desc: "Score 150,000 points in Firefight", target: 150000, xp: 18000 },
  { id: 53, cat: 1, period: 1, title: "Skull Collector", desc: "Score 125 headshot kills in Firefight", target: 125, xp: 12500 },
  { id: 54, cat: 1, period: 1, title: "Generator Guardian", desc: "Complete 5 full Firefight Sets", target: 5, xp: 24000 },
  { id: 55, cat: 1, period: 1, title: "Army of One", desc: "Kill 900 enemies in Firefight", target: 900, xp: 21000 },
  { id: 56, cat: 1, period: 1, title: "Endurance Runner", desc: "Clear 50 waves in Firefight", target: 50, xp: 20000 },
  { id: 57, cat: 1, period: 1, title: "Hand-to-Hand Helljumper", desc: "Get 80 melee kills in Firefight", target: 80, xp: 14000 },
  { id: 58, cat: 1, period: 1, title: "Ordnance Barrage", desc: "Get 75 grenade kills in Firefight", target: 75, xp: 14000 },
  { id: 59, cat: 1, period: 1, title: "Warzone Blitz", desc: "Get 120 melee or grenade kills in Firefight", target: 120, xp: 15000 },
  { id: 60, cat: 1, period: 1, title: "High Command Target", desc: "Kill 85 Boss or Heavy enemies in Firefight", target: 85, xp: 21000 },
  { id: 61, cat: 1, period: 1, title: "Quarter Million", desc: "Score 250,000 points in Firefight", target: 250000, xp: 23000 },
  { id: 62, cat: 1, period: 1, title: "Laser Focus", desc: "Score 225 headshot kills in Firefight", target: 225, xp: 17500 },
  { id: 63, cat: 1, period: 1, title: "Centurion Defense", desc: "Clear 20 waves in Firefight", target: 20, xp: 11500 },
  // Multiplayer Daily (64..79)
  { id: 64, cat: 2, period: 0, title: "Spartan Skirmish", desc: "Complete 1 Multiplayer match", target: 1, xp: 3000 },
  { id: 65, cat: 2, period: 0, title: "Slayer Specialist", desc: "Get 15 kills in Multiplayer", target: 15, xp: 3500 },
  { id: 66, cat: 2, period: 0, title: "Headhunter", desc: "Get 5 headshot kills in Multiplayer", target: 5, xp: 3000 },
  { id: 67, cat: 2, period: 0, title: "Beatdown Artist", desc: "Get 5 melee kills in Multiplayer", target: 5, xp: 2500 },
  { id: 68, cat: 2, period: 0, title: "Medal Collector", desc: "Earn 10 medals across any mode", target: 10, xp: 3000 },
  { id: 69, cat: 2, period: 0, title: "Combat Assist", desc: "Earn 1,500 points in Multiplayer", target: 1500, xp: 2500 },
  { id: 70, cat: 2, period: 0, title: "Arena Victor", desc: "Win 1 Multiplayer match", target: 1, xp: 4500 },
  { id: 71, cat: 2, period: 0, title: "Team Wingman", desc: "Record 5 assists in Multiplayer", target: 5, xp: 3000 },
  { id: 72, cat: 2, period: 0, title: "Blast Radius", desc: "Get 4 grenade kills in Multiplayer", target: 4, xp: 3000 },
  { id: 73, cat: 2, period: 0, title: "Close Range Clash", desc: "Get 8 melee/grenade kills in Multiplayer", target: 8, xp: 3500 },
  { id: 74, cat: 2, period: 0, title: "Custom Party Night", desc: "Play 1 Custom / Social MP match", target: 1, xp: 3500 },
  { id: 75, cat: 2, period: 0, title: "Hot Streak", desc: "Get 30 kills in Multiplayer", target: 30, xp: 5000 },
  { id: 76, cat: 2, period: 0, title: "Pistol Whip", desc: "Get 12 headshot kills in Multiplayer", target: 12, xp: 4500 },
  { id: 77, cat: 2, period: 0, title: "Double Shift", desc: "Complete 3 Multiplayer matches", target: 3, xp: 5000 },
  { id: 78, cat: 2, period: 0, title: "Silver Chest", desc: "Earn 20 medals in Multiplayer/Arena", target: 20, xp: 4500 },
  { id: 79, cat: 2, period: 0, title: "Victory Lap", desc: "Win 2 Multiplayer matches", target: 2, xp: 6000 },
  // Multiplayer Weekly (80..95)
  { id: 80, cat: 2, period: 1, title: "Arena Gladiator", desc: "Complete 5 Multiplayer matches", target: 5, xp: 14000 },
  { id: 81, cat: 2, period: 1, title: "Centurion Slayer", desc: "Get 75 kills in Multiplayer", target: 75, xp: 16000 },
  { id: 82, cat: 2, period: 1, title: "Precision Spartan", desc: "Get 25 headshot kills in Multiplayer", target: 25, xp: 12500 },
  { id: 83, cat: 2, period: 1, title: "Close Combatant", desc: "Get 20 melee or grenade kills in Multiplayer", target: 20, xp: 12000 },
  { id: 84, cat: 2, period: 1, title: "Decorated Veteran", desc: "Earn 50 medals across any mode", target: 50, xp: 15000 },
  { id: 85, cat: 2, period: 1, title: "Score Leader", desc: "Earn 7,500 points in Multiplayer", target: 7500, xp: 14000 },
  { id: 86, cat: 2, period: 1, title: "Championship Run", desc: "Win 5 Multiplayer matches", target: 5, xp: 18000 },
  { id: 87, cat: 2, period: 1, title: "Support Specialist", desc: "Record 25 assists in Multiplayer", target: 25, xp: 13500 },
  { id: 88, cat: 2, period: 1, title: "Action Sack Host", desc: "Complete 4 Custom / Social MP matches", target: 4, xp: 14000 },
  { id: 89, cat: 2, period: 1, title: "Marathon Spartan", desc: "Complete 10 Multiplayer matches", target: 10, xp: 20000 },
  { id: 90, cat: 2, period: 1, title: "Apex Predator", desc: "Get 150 kills in Multiplayer", target: 150, xp: 22000 },
  { id: 91, cat: 2, period: 1, title: "Assassin's Creed", desc: "Get 25 melee kills in Multiplayer", target: 25, xp: 13000 },
  { id: 92, cat: 2, period: 1, title: "Plasma Pitcher", desc: "Get 20 grenade kills in Multiplayer", target: 20, xp: 13000 },
  { id: 93, cat: 2, period: 1, title: "Sharpshooter Elite", desc: "Get 50 headshot kills in Multiplayer", target: 50, xp: 18000 },
  { id: 94, cat: 2, period: 1, title: "Showcase Legend", desc: "Earn 100 medals across any mode", target: 100, xp: 21000 },
  { id: 95, cat: 2, period: 1, title: "Dominion", desc: "Win 8 Multiplayer matches", target: 8, xp: 24000 }
];

function currentUtcDayId() {
  return Math.floor(Date.now() / 86400000);
}

function currentUtcWeekId() {
  return Math.floor((Math.floor(Date.now() / 1000) - 345600) / 604800);
}

function selectActiveChallengeIndices(category, period, periodId) {
  const poolIndices = [];
  for (let i = 0; i < CHALLENGE_POOL.length; i++) {
    if (CHALLENGE_POOL[i].cat === category && CHALLENGE_POOL[i].period === period) {
      poolIndices.push(i);
    }
  }
  const n = poolIndices.length;
  if (n === 0) return [];
  const pid = Math.max(0, Number(periodId || 0));
  const cycle = Math.floor(pid / 4);
  const slot = pid % 4;
  let seed = (Math.imul(cycle >>> 0, 2654435761) ^ Math.imul((category + 1) >>> 0, 0x9e3779b9) ^ Math.imul((period + 1) >>> 0, 0x85ebca6b)) >>> 0;
  for (let i = n - 1; i > 0; i--) {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    const j = (seed >>> 16) % (i + 1);
    const tmp = poolIndices[i];
    poolIndices[i] = poolIndices[j];
    poolIndices[j] = tmp;
  }
  const start = (slot * 4) % n;
  return [0, 1, 2, 3].map((k) => poolIndices[(start + k) % n]);
}

function getTrustBadgeMeta(tier) {
  switch (String(tier || "legacy").toLowerCase()) {
    case "attested":
      return { cls: "trust-attested", label: "PEER ATTESTED" };
    case "verified":
      return { cls: "trust-verified", label: "HMAC VERIFIED" };
    case "flagged":
      return { cls: "trust-flagged", label: "FLAGGED" };
    default:
      return { cls: "trust-legacy", label: "LEGACY" };
  }
}

function escapeHtml(s) {
  return String(s || "").replace(/[<>&"']/g, (c) => ({
    "<": "&lt;",
    ">": "&gt;",
    "&": "&amp;",
    '"': "&quot;",
    "'": "&#39;"
  }[c]));
}

function computeAchievementStats(achMap, lo = 0, hi = 0) {
  const normalizedMap = {};
  let score = 0;
  let unlocked = 0;

  ACHIEVEMENT_DEFINITIONS.forEach((def) => {
    let isSet = false;
    if (achMap && typeof achMap === "object" && achMap[def.key] !== undefined) {
      isSet = Boolean(Number(achMap[def.key]));
    } else if (def.idx < 32) {
      isSet = ((Number(lo) >>> def.idx) & 1) !== 0;
    } else {
      isSet = ((Number(hi) >>> (def.idx - 32)) & 1) !== 0;
    }
    normalizedMap[def.key] = isSet ? 1 : 0;
    if (isSet) {
      score += def.points;
      unlocked++;
    }
  });

  return { achievements: normalizedMap, achievement_score: score, achievements_unlocked: unlocked };
}

/**
 * MCC 30-Rank Military Progression & 11 Tour Shield Tier Palettes
 * Matches port/linux/game/firefight_stats.c and port/linux/game/firefight_hud.c
 */
const MCC_RANK_NAMES = [
  "Rookie",
  "Recruit",
  "Private",
  "Private Second Class",
  "Private First Class",
  "Lance Corporal",
  "Corporal",
  "Sergeant",
  "Sergeant Second Class",
  "Sergeant First Class",
  "Staff Sergeant",
  "Gunnery Sergeant",
  "First Sergeant",
  "Sergeant Major",
  "Command Sergeant Major",
  "Warrant Officer",
  "Warrant Officer Third Class",
  "Warrant Officer Second Class",
  "Warrant Officer First Class",
  "Chief Warrant Officer",
  "Second Lieutenant",
  "First Lieutenant",
  "Captain",
  "Major",
  "Lieutenant Colonel",
  "Colonel",
  "Brigadier General",
  "Major General",
  "Lieutenant General",
  "General"
];

const MCC_TOUR_NAMES = [
  "Tour 1 (Tier 11)",
  "Tour 2 (Tier 10)",
  "Tour 3 (Tier 9)",
  "Tour 4 (Tier 8)",
  "Tour 5 (Tier 7)",
  "Tour 6 (Tier 6)",
  "Tour 7 (Tier 5)",
  "Tour 8 (Tier 4)",
  "Tour 9 (Tier 3)",
  "Tour 10 (Tier 2)",
  "Tour 11 (Tier 1)"
];

const MCC_TOUR_RANK_XP = [
  [3000, 4000, 6000, 8000, 11000, 14000, 17000, 21000, 26000, 30000, 35000, 40000, 46000, 52000, 58000, 64000, 71000, 78000, 85000, 92000, 100000, 106000, 111000, 117000, 123000, 129000, 136000, 144000, 152000, 160000],
  [20000, 21000, 23000, 26000, 29000, 33000, 37000, 42000, 47000, 53000, 59000, 66000, 73000, 80000, 88000, 96000, 104000, 113000, 122000, 132000, 141000, 151000, 160000, 168000, 176000, 184000, 193000, 202000, 211000, 220000],
  [40000, 41000, 43000, 46000, 50000, 55000, 62000, 69000, 77000, 86000, 96000, 107000, 118000, 131000, 144000, 158000, 173000, 189000, 206000, 223000, 241000, 260000, 280000, 300000, 321000, 339000, 354000, 369000, 384000, 400000],
  [66000, 67000, 70000, 74000, 80000, 88000, 98000, 109000, 122000, 137000, 153000, 171000, 191000, 212000, 235000, 260000, 287000, 315000, 345000, 377000, 410000, 445000, 482000, 521000, 561000, 594000, 620000, 646000, 673000, 700000],
  [110000, 111000, 115000, 122000, 132000, 146000, 162000, 181000, 204000, 230000, 260000, 293000, 330000, 370000, 415000, 463000, 515000, 571000, 631000, 695000, 763000, 836000, 912000, 993000, 1044000, 1094000, 1144000, 1195000, 1247000, 1300000],
  [180000, 182000, 188000, 199000, 216000, 238000, 264000, 296000, 333000, 376000, 424000, 477000, 537000, 602000, 674000, 751000, 835000, 924000, 1020000, 1123000, 1232000, 1347000, 1469000, 1598000, 1681000, 1762000, 1844000, 1928000, 2013000, 2100000],
  [290000, 293000, 302000, 319000, 344000, 377000, 419000, 468000, 526000, 593000, 669000, 753000, 847000, 951000, 1064000, 1187000, 1320000, 1463000, 1617000, 1781000, 1956000, 2142000, 2339000, 2547000, 2708000, 2844000, 2980000, 3119000, 3259000, 3400000],
  [460000, 464000, 479000, 505000, 545000, 598000, 664000, 742000, 834000, 941000, 1061000, 1196000, 1347000, 1512000, 1694000, 1891000, 2105000, 2335000, 2583000, 2848000, 3130000, 3430000, 3749000, 4086000, 4369000, 4590000, 4814000, 5040000, 5269000, 5500000],
  [740000, 747000, 770000, 813000, 877000, 962000, 1068000, 1194000, 1343000, 1514000, 1708000, 1925000, 2167000, 2433000, 2725000, 3042000, 3386000, 3756000, 4154000, 4579000, 5033000, 5515000, 6027000, 6568000, 7004000, 7356000, 7712000, 8071000, 8434000, 8800000],
  [1180000, 1191000, 1229000, 1299000, 1403000, 1541000, 1712000, 1918000, 2158000, 2434000, 2747000, 3097000, 3485000, 3912000, 4380000, 4888000, 5437000, 6029000, 6663000, 7341000, 8063000, 8830000, 9642000, 10501000, 11145000, 11706000, 12272000, 12843000, 13419000, 14000000],
  [3000000, 3022000, 3119000, 3317000, 3632000, 4078000, 4669000, 5416000, 6333000, 7430000, 8719000, 10212000, 11919000, 13851000, 16018000, 18430000, 21099000, 24034000, 27245000, 30742000, 34535000, 38634000, 43049000, 47789000, 52864000, 58285000, 64060000, 70200000, 85399000, 100000000]
];

const MCC_TOUR_PALETTES = [
  { bg: "#6b4224", border: "#cd8548", inner: "#3c2312", fg: "#ffe1be", name: "Tier 11" },
  { bg: "#4e5a6b", border: "#bed0e6", inner: "#2a313c", fg: "#f2f7ff", name: "Tier 10" },
  { bg: "#826216", border: "#ffcf45", inner: "#48350b", fg: "#fff5be", name: "Tier 9" },
  { bg: "#2b6c7a", border: "#6be1f7", inner: "#163942", fg: "#e1fbff", name: "Tier 8" },
  { bg: "#1c448c", border: "#529bff", inner: "#0e224b", fg: "#dceeff", name: "Tier 7" },
  { bg: "#19663c", border: "#40e182", inner: "#0d361f", fg: "#dcffea", name: "Tier 6" },
  { bg: "#5a2882", border: "#be6ef5", inner: "#2f1346", fg: "#f3e1ff", name: "Tier 5" },
  { bg: "#841c26", border: "#ff5564", inner: "#480e14", fg: "#ffe1e4", name: "Tier 4" },
  { bg: "#1e222c", border: "#ffd452", inner: "#0c0e13", fg: "#ffe68c", name: "Tier 3" },
  { bg: "#5c1452", border: "#ffdc55", inner: "#30092b", fg: "#fff2aa", name: "Tier 2" },
  { bg: "#0f3d62", border: "#6effeb", inner: "#071f33", fg: "#ffffff", name: "Tier 1" }
];

const HALO_EMBLEM_COLORS = [
  "#ececec", // 0: White
  "#26262a", // 1: Black
  "#d62b2b", // 2: Red
  "#245ee0", // 3: Blue
  "#7e848c", // 4: Gray
  "#f0c829", // 5: Yellow
  "#33a63c", // 6: Green
  "#f278b0", // 7: Pink
  "#853cc4", // 8: Purple
  "#29d4e6", // 9: Cyan
  "#1f42a6", // 10: Cobalt
  "#f0801f", // 11: Orange
  "#1f968c", // 12: Teal
  "#5e8049", // 13: Sage
  "#754e30", // 14: Brown
  "#c7b080", // 15: Tan
  "#821c26", // 16: Maroon
  "#f0736b"  // 17: Salmon
];

const HALO_COLOR_NAMES = [
  "White", "Black", "Red", "Blue", "Gray", "Yellow",
  "Green", "Pink", "Purple", "Cyan", "Cobalt", "Orange",
  "Teal", "Sage", "Brown", "Tan", "Maroon", "Salmon"
];

const SPARTAN_PRESETS = [
  { id: 0, name: "MK-V Standard", primary: 6, secondary: 5, visor: 5, regions: [0, 0, 0, 0, 0, 0, 0, 0] },
  { id: 1, name: "ODST Drop Pod", primary: 4, secondary: 1, visor: 9, regions: [1, 1, 1, 1, 1, 1, 1, 1] },
  { id: 2, name: "CQB Breacher", primary: 2, secondary: 0, visor: 5, regions: [2, 2, 2, 2, 2, 2, 2, 2] },
  { id: 3, name: "Recon Stealth", primary: 13, secondary: 11, visor: 11, regions: [3, 3, 3, 3, 3, 3, 3, 3] },
  { id: 4, name: "Legendary Cmdr", primary: 10, secondary: 5, visor: 5, regions: [3, 3, 3, 3, 3, 3, 3, 3] }
];

const ELITE_PRESETS = [
  { id: 0, name: "Elite Minor", primary: 10, secondary: 9, visor: 9, regions: [0, 0, 0, 0, 0, 0, 0, 0] },
  { id: 1, name: "Elite Major", primary: 2, secondary: 5, visor: 9, regions: [1, 0, 0, 0, 0, 0, 0, 0] },
  { id: 2, name: "Commander / Zealot", primary: 5, secondary: 0, visor: 9, regions: [1, 1, 1, 0, 0, 0, 0, 0] },
  { id: 3, name: "Spec-Ops Stealth", primary: 1, secondary: 8, visor: 8, regions: [0, 0, 0, 0, 0, 0, 0, 0] },
  { id: 4, name: "Custom Modular", primary: 9, secondary: 11, visor: 5, regions: [0, 0, 0, 0, 0, 0, 0, 0] }
];

const COUNTRY_FLAGS = [
  { code: "AU", name: "Australia", grad: "linear-gradient(135deg, #002b7f 55%, #e4002b 100%)" },
  { code: "NZ", name: "New Zealand", grad: "linear-gradient(135deg, #00247d 60%, #cc142b 100%)" },
  { code: "US", name: "United States", grad: "linear-gradient(180deg, #b22234 0%, #3c3b6e 50%, #b22234 100%)" },
  { code: "UK", name: "United Kingdom", grad: "linear-gradient(135deg, #012169 40%, #c8102e 60%, #012169 100%)" },
  { code: "CA", name: "Canada", grad: "linear-gradient(90deg, #d80621 25%, #f5f5f5 50%, #d80621 75%)" },
  { code: "JP", name: "Japan", grad: "radial-gradient(circle at 50% 50%, #bc002d 28%, #f0f2f5 30%)" },
  { code: "DE", name: "Germany", grad: "linear-gradient(180deg, #121212 33%, #dd0000 66%, #ffce00 100%)" },
  { code: "FR", name: "France", grad: "linear-gradient(90deg, #0055a4 33%, #efefef 66%, #ef4135 100%)" },
  { code: "BR", name: "Brazil", grad: "linear-gradient(135deg, #009c3b 45%, #ffdf00 70%, #002776 100%)" },
  { code: "MX", name: "Mexico", grad: "linear-gradient(90deg, #006847 33%, #efefef 66%, #ce1126 100%)" },
  { code: "SE", name: "Sweden", grad: "linear-gradient(135deg, #006aa7 55%, #fecc00 85%)" },
  { code: "KR", name: "South Korea", grad: "linear-gradient(135deg, #cd2e3a 40%, #0047a0 75%, #16181c 100%)" },
  { code: "IE", name: "Ireland", grad: "linear-gradient(90deg, #169b62 33%, #f5f7fa 66%, #ff883e 100%)" },
  { code: "SC", name: "Scotland", grad: "linear-gradient(135deg, #005eb8 55%, #ffffff 100%)" },
  { code: "ES", name: "Spain", grad: "linear-gradient(180deg, #aa151b 25%, #f1bf00 50%, #aa151b 75%)" },
  { code: "IT", name: "Italy", grad: "linear-gradient(90deg, #009246 33%, #f5f7fa 66%, #ce2b37 100%)" },
  { code: "NL", name: "Netherlands", grad: "linear-gradient(180deg, #ae1c28 33%, #f5f7fa 66%, #21468b 100%)" },
  { code: "PL", name: "Poland", grad: "linear-gradient(180deg, #f5f7fa 50%, #dc143c 50%)" },
  { code: "NO", name: "Norway", grad: "linear-gradient(135deg, #ba0c2f 55%, #00205b 95%)" },
  { code: "FI", name: "Finland", grad: "linear-gradient(135deg, #f5f7fa 50%, #003580 85%)" },
  { code: "AR", name: "Argentina", grad: "linear-gradient(180deg, #74acdf 33%, #ffffff 50%, #74acdf 75%)" },
  { code: "CL", name: "Chile", grad: "linear-gradient(135deg, #0039a6 45%, #d52b1e 85%)" },
  { code: "PH", name: "Philippines", grad: "linear-gradient(135deg, #0038a8 45%, #ce1126 85%)" },
  { code: "ZA", name: "South Africa", grad: "linear-gradient(135deg, #007749 40%, #ffb81c 70%, #001489 100%)" }
];

const WEAPON_MASTERY_NAMES = [
  "M6D Magnum", "MA5B Assault Rifle", "M90 Shotgun", "S2 AM Sniper", "M19 Rocket",
  "Plasma Pistol", "Plasma Rifle", "Needler", "Flamethrower", "Fuel Rod Gun"
];

const CAMPAIGN_MISSION_NAMES = [
  "01 Pillar of Autumn", "02 Halo", "03 Truth & Reconciliation", "04 Silent Cartographer",
  "05 Assault on C.R.", "06 343 Guilty Spark", "07 The Library",
  "08 Two Betrayals", "09 Keyes", "10 The Maw"
];

const ELITE_PRESET_NAMES = ["Minor", "Major", "Commander / Zealot", "SpecOps", "Custom"];
const SPARTAN_PRESET_NAMES = ["Mk V Standard", "ODST Drop", "CQB Breacher", "Recon Stealth", "Legendary Cmdr"];

const MCC_NAMEPLATE_THEMES = [
  { name: "UNSC Standard", bg: "linear-gradient(90deg, rgba(11,30,56,0.92), rgba(5,13,28,0.92))", border: "#2896ff" },
  { name: "Pillar of Autumn", bg: "linear-gradient(90deg, rgba(28,38,52,0.94), rgba(12,17,24,0.94))", border: "#68b8ff" },
  { name: "ODST Drop Pod", bg: "linear-gradient(90deg, rgba(26,30,38,0.94), rgba(11,13,18,0.94))", border: "#f09824" },
  { name: "Golden Warthog", bg: "linear-gradient(90deg, rgba(27,41,22,0.94), rgba(11,18,9,0.94))", border: "#e8c242" },
  { name: "Covenant Empire", bg: "linear-gradient(90deg, rgba(36,15,61,0.94), rgba(15,6,28,0.94))", border: "#c058ff" },
  { name: "Halo Ring", bg: "linear-gradient(90deg, rgba(8,40,50,0.94), rgba(4,16,26,0.94))", border: "#3ce8d8" },
  { name: "Forerunner Glyph", bg: "linear-gradient(90deg, rgba(20,28,36,0.94), rgba(8,11,16,0.94))", border: "#ffd868" },
  { name: "Firefight Veteran", bg: "linear-gradient(90deg, rgba(59,20,12,0.94), rgba(26,7,4,0.94))", border: "#ff682c" },
  { name: "Legendary Shield", bg: "linear-gradient(90deg, rgba(54,13,18,0.94), rgba(24,5,8,0.94))", border: "#f2c038" },
  { name: "Reclaimer", bg: "linear-gradient(90deg, rgba(13,43,62,0.94), rgba(30,12,46,0.94))", border: "#ffdf60" },
  { name: "[ANIM] Legendary Champion", bg: "linear-gradient(90deg, rgba(64,18,22,0.95), rgba(20,8,38,0.95))", border: "#ffd040" },
  { name: "[ANIM] Firefight Immortal", bg: "linear-gradient(90deg, rgba(66,26,10,0.95), rgba(18,10,24,0.95))", border: "#ff7a30" },
  { name: "[ANIM] Mythic Skullmaster", bg: "linear-gradient(90deg, rgba(38,14,58,0.95), rgba(12,18,36,0.95))", border: "#d068ff" },
  { name: "[ANIM] Slipspace Rupture", bg: "linear-gradient(90deg, rgba(22,12,62,0.95), rgba(8,30,52,0.95))", border: "#68c8ff" },
  { name: "[ANIM] Master Reclaimer", bg: "linear-gradient(90deg, rgba(10,44,58,0.95), rgba(46,34,12,0.95))", border: "#72f0e8" },
  { name: "[ANIM] Inheritor", bg: "linear-gradient(90deg, rgba(16,38,68,0.95), rgba(52,18,62,0.95))", border: "#88ecff" }
];

const COSMETICS_CACHE_VER = "5.20.1";

const EMBLEM_BASE_24 = [
  "Wolf", "Falcon", "Anvil", "Orbital Compass", "Crossed Sabers", "Sentinel Eye",
  "Crown", "Nova Star", "Dragon", "Lion", "Owl", "Shark",
  "Scorpion", "Lightning", "Anchor", "Rocket", "Shield Crest", "Atomic",
  "Cyber Skull", "Ace of Spades", "Prism Diamond", "Trident", "Winged Blade", "Hex Star"
];
const EMBLEM_FRAME_SUFFIXES = ["", " (Ring)", " (Hex)", " (Octa)", " (Arc)", " (Wings)", " (Crest)"];
const EMBLEM_S2_NAMES = [
  "Spartan Visor", "Energy Blade", "Orbital Ring", "Drop Pod", "Warthog Wheel", "Plasma Core", "Biohazard", "Radiation",
  "Crosshairs", "Flaming Skull", "Valkyrie Helm", "Twin Axes", "Phoenix Rising", "Cobra Strike", "Bear Claw", "Hornet",
  "Spartan Spear", "Killstreak Star", "Flag Runner", "Crown Skull", "Forerunner Glyph", "Sentinel Beam", "Flood Spore", "Aegis Gate",
  "Slipspace Portal", "Supernova", "Tactical Compass", "Winged Chevron", "Iron Fist", "Manta", "Juggernaut", "Reclaimer Crest"
];
const EMBLEM_BG_NAMES = [
  "None", "Circle", "Shield", "Diamond", "Hexagon", "Octagon", "Cross", "Square",
  "Star", "Banner", "Chevron", "Oval", "Cog Gear", "Winged Crest", "Forerunner Ring", "Mythic Laurel"
];

function getEmblemFgName(fgIdx) {
  const idx = Math.max(0, Math.min(195, Number(fgIdx || 0)));
  if (idx >= 164) return EMBLEM_S2_NAMES[idx - 164] || `Reclaimer Emblem #${idx}`;
  const frame = EMBLEM_FRAME_SUFFIXES[Math.floor(idx / 24)] || "";
  return `${EMBLEM_BASE_24[idx % 24] || "Emblem"}${frame}`;
}

const SEASON2_NP_NAMES = [
  "Autumn Orbit", "Blood Gulch Canyon", "Sidewinder Glacier", "Silent Cartographer",
  "Truth & Reconciliation", "Two Betrayals Snowfall", "Chill Out Reactor", "Hang 'Em High Catwalks",
  "UNSC Pillar Crew", "ODST Helljumpers", "MJOLNIR Mk.V Foundry", "Sangheili Zealot",
  "Spec-Ops Stealth", "Mgalekgolo Bond", "Quarantine Zone", "Forerunner Sentinels",
  "Slipspace Transit", "Control Room Spire", "Maw Reactor Run", "Library Index Vault",
  "LASO Veteran", "Killtacular Surge", "Cartographer Prime", "Reclaimer Ascendant"
];

const VISOR_STYLES = [
  { id: 0,  name: "Standard Gold",        hi: "#facc15", lo: "#854d0e", stock: 5 },
  { id: 1,  name: "UNSC Chrome",          hi: "#e2e8f0", lo: "#475569", stock: 0 },
  { id: 2,  name: "Field Olive",          hi: "#84a96c", lo: "#364d29", stock: 13 },
  { id: 3,  name: "Cobalt MK-V",          hi: "#3b82f6", lo: "#1e3a8a", stock: 10 },
  { id: 4,  name: "Midnight Obsidian",    hi: "#475569", lo: "#090d16", stock: 1 },
  { id: 5,  name: "Crimson Stalker",      hi: "#ef4444", lo: "#7f1d1d", stock: 2 },
  { id: 6,  name: "Emerald Cartographer", hi: "#22c55e", lo: "#14532d", stock: 6 },
  { id: 7,  name: "Slipspace Cyan",       hi: "#22d3ee", lo: "#0e7490", stock: 9 },
  { id: 8,  name: "Covenant Violet",      hi: "#a855f7", lo: "#4c1d95", stock: 8 },
  { id: 9,  name: "Blood Gulch Copper",   hi: "#fb923c", lo: "#7c2d12", stock: 14 },
  { id: 10, name: "Arctic Platinum",      hi: "#f8fafc", lo: "#64748b", stock: 0 },
  { id: 11, name: "Flood Necrotic",       hi: "#a3e635", lo: "#365314", stock: 13 },
  { id: 12, name: "Cortana Hologram",     hi: "#60a5fa", lo: "#1d4ed8", stock: 3 },
  { id: 13, name: "Solar Flare",          hi: "#fde047", lo: "#ea580c", stock: 5 },
  { id: 14, name: "Forerunner Hardlight", hi: "#67e8f9", lo: "#6366f1", stock: 9 },
  { id: 15, name: "Mythic Prism",         hi: "#f472b6", lo: "#38bdf8", stock: 7 }
];

function getVisorStyleInfo(armor) {
  const vsId = armor && armor.visor_style !== undefined && armor.visor_style !== null
    ? Math.max(0, Math.min(15, Number(armor.visor_style) || 0))
    : -1;
  if (vsId >= 0) return VISOR_STYLES[vsId] || VISOR_STYLES[0];
  const vc = armor ? Math.max(0, Math.min(17, Number(armor.visor_color ?? 5) || 0)) : 5;
  const fallback = VISOR_STYLES.find((v) => v.stock === vc);
  return fallback || VISOR_STYLES[0];
}

const ARMOR_EFFECTS = [
  { id: 0,  slug: "fx_none",             name: "None (Standard)",     anchor: "none",  style: "none",      hi: "#64748b", lo: "#1e293b" },
  { id: 1,  slug: "fx_shield_shimmer",   name: "Shield Shimmer",      anchor: "spine", style: "aura",      hi: "#38bdf8", lo: "#0369a1" },
  { id: 2,  slug: "fx_cryo_vapor",       name: "Cryo Mist",           anchor: "head",  style: "mist",      hi: "#bae6fd", lo: "#0284c7" },
  { id: 3,  slug: "fx_tactical_spark",   name: "Overcharge Sparks",   anchor: "spine", style: "sparks",    hi: "#facc15", lo: "#b45309" },
  { id: 4,  slug: "fx_covenant_plasma",  name: "Covenant Plasma",     anchor: "head",  style: "flame",     hi: "#a855f7", lo: "#4c1d95" },
  { id: 5,  slug: "fx_emerald_pulse",    name: "Sentinel Pulse",      anchor: "spine", style: "ring",      hi: "#22c55e", lo: "#14532d" },
  { id: 6,  slug: "fx_blood_embers",     name: "Canyon Embers",       anchor: "spine", style: "sparks",    hi: "#fb923c", lo: "#9a3412" },
  { id: 7,  slug: "fx_glacial_drift",    name: "Sidewinder Flurry",   anchor: "aura",  style: "mist",      hi: "#e0f2fe", lo: "#0ea5e9" },
  { id: 8,  slug: "fx_flood_pestilence", name: "Flood Pestilence",    anchor: "spine", style: "spore",     hi: "#a3e635", lo: "#365314" },
  { id: 9,  slug: "fx_grunt_confetti",   name: "Grunt Birthday",      anchor: "head",  style: "confetti",  hi: "#f472b6", lo: "#fde047" },
  { id: 10, slug: "fx_crimson_inferno",  name: "Solar Flame",         anchor: "head",  style: "flame",     hi: "#fb923c", lo: "#dc2626" },
  { id: 11, slug: "fx_cartographer_ring",name: "Cartographer Halo",   anchor: "head",  style: "ring",      hi: "#67e8f9", lo: "#2563eb" },
  { id: 12, slug: "fx_slipspace_storm",  name: "Slipspace Lightning", anchor: "spine", style: "lightning", hi: "#38bdf8", lo: "#6366f1" },
  { id: 13, slug: "fx_inclement_flame",  name: "Blue Flame",          anchor: "head",  style: "flame",     hi: "#60a5fa", lo: "#1d4ed8" },
  { id: 14, slug: "fx_hardlight_crown",  name: "Hardlight Crown",     anchor: "head",  style: "ring",      hi: "#67e8f9", lo: "#818cf8" },
  { id: 15, slug: "fx_mythic_supernova", name: "Mythic Supernova",    anchor: "aura",  style: "lightning", hi: "#f472b6", lo: "#38bdf8" }
];

function getArmorFxInfo(armor) {
  const fxId = armor && armor.armor_fx !== undefined && armor.armor_fx !== null
    ? Math.max(0, Math.min(15, Number(armor.armor_fx) || 0))
    : 0;
  return ARMOR_EFFECTS[fxId] || ARMOR_EFFECTS[0];
}

const WEAPON_SKINS = [
  { id: 0,  slug: "ws_stock",             name: "Standard Issue",       hi: "#94a3b8", lo: "#334155", spec: "#cbd5e1" },
  { id: 1,  slug: "ws_unsc_olive",        name: "UNSC Field Olive",     hi: "#84a96c", lo: "#364d29", spec: "#a3be8c" },
  { id: 2,  slug: "ws_desert_tan",        name: "Canyon Desert Tan",    hi: "#d6b47c", lo: "#785830", spec: "#eed6a8" },
  { id: 3,  slug: "ws_odst_matte",        name: "ODST Matte Carbon",    hi: "#64748b", lo: "#0f172a", spec: "#94a3b8" },
  { id: 4,  slug: "ws_pillar_alloy",      name: "Pillar Alloy",         hi: "#cbd5e1", lo: "#475569", spec: "#f8fafc" },
  { id: 5,  slug: "ws_blood_rust",        name: "Gulch Rust",           hi: "#ea580c", lo: "#7c2d12", spec: "#fb923c" },
  { id: 6,  slug: "ws_aotcr_tiger",       name: "AOTCR Snow Tiger",     hi: "#e2e8f0", lo: "#38bdf8", spec: "#f0f9ff" },
  { id: 7,  slug: "ws_truth_purple",      name: "Truth & Recon Purple", hi: "#a855f7", lo: "#3b0764", spec: "#d8b4fe" },
  { id: 8,  slug: "ws_cartographer",      name: "Cartographer Azure",   hi: "#38bdf8", lo: "#0c4a6e", spec: "#7dd3fc" },
  { id: 9,  slug: "ws_flood_corrupt",     name: "Flood Corruption",     hi: "#a3e635", lo: "#365314", spec: "#bef264" },
  { id: 10, slug: "ws_crimson_hazard",    name: "Maw Reactor Hazard",   hi: "#ef4444", lo: "#7f1d1d", spec: "#facc15" },
  { id: 11, slug: "ws_zealot_gold",       name: "Sangheili Gold",       hi: "#facc15", lo: "#854d0e", spec: "#fef08a" },
  { id: 12, slug: "ws_sentinel_bronze",   name: "Sentinel Forge",       hi: "#f59e0b", lo: "#451a03", spec: "#67e8f9" },
  { id: 13, slug: "ws_specops_stealth",   name: "Spec-Ops Obsidian",    hi: "#6366f1", lo: "#111827", spec: "#a5b4fc" },
  { id: 14, slug: "ws_hardlight_circuit", name: "Hardlight Circuit",    hi: "#67e8f9", lo: "#312e81", spec: "#e0f2fe" },
  { id: 15, slug: "ws_mythic_reclaimer",  name: "Mythic Reclaimer",     hi: "#f472b6", lo: "#0e7490", spec: "#fde047" }
];

const ARMOR_SKINS = [
  { id: 0,  slug: "as_stock",             name: "Standard MJOLNIR",     hi: "#94a3b8", lo: "#334155", spec: "#cbd5e1" },
  { id: 1,  slug: "as_mk5_olive",         name: "Mk.V Olive Coating",   hi: "#658a4c", lo: "#26381c", spec: "#a3be8c" },
  { id: 2,  slug: "as_arctic_white",      name: "Sidewinder Arctic",    hi: "#e2e8f0", lo: "#64748b", spec: "#ffffff" },
  { id: 3,  slug: "as_cobalt_steel",      name: "UNSC Naval Cobalt",    hi: "#3b82f6", lo: "#1e3a8a", spec: "#93c5fd" },
  { id: 4,  slug: "as_pillar_titanium",   name: "Pillar Titanium",      hi: "#cbd5e1", lo: "#334155", spec: "#f8fafc" },
  { id: 5,  slug: "as_canyon_ochre",      name: "Blood Gulch Ochre",    hi: "#d97706", lo: "#78350f", spec: "#fdba74" },
  { id: 6,  slug: "as_aotcr_frost",       name: "AOTCR Snow Tiger",     hi: "#bae6fd", lo: "#1e40af", spec: "#f0f9ff" },
  { id: 7,  slug: "as_truth_covenant",    name: "Truth & Recon Alloy",  hi: "#a855f7", lo: "#4c1d95", spec: "#e9d5ff" },
  { id: 8,  slug: "as_swamp_343",         name: "343 Swamp Recon",      hi: "#22c55e", lo: "#14532d", spec: "#86efac" },
  { id: 9,  slug: "as_flood_blight",      name: "Flood Corruption",     hi: "#a3e635", lo: "#3f6212", spec: "#d9f99d" },
  { id: 10, slug: "as_crimson_valkyrie",  name: "Crimson Valkyrie",     hi: "#ef4444", lo: "#7f1d1d", spec: "#fca5a5" },
  { id: 11, slug: "as_odst_obsidian",     name: "Helljumper Stealth",   hi: "#475569", lo: "#090d16", spec: "#94a3b8" },
  { id: 12, slug: "as_sentinel_gold",     name: "Sentinel Gilded",      hi: "#facc15", lo: "#713f12", spec: "#fef9c3" },
  { id: 13, slug: "as_cortana_holo",      name: "Rampant Hologram",     hi: "#60a5fa", lo: "#1e3a8a", spec: "#bfdbfe" },
  { id: 14, slug: "as_hardlight_circuit", name: "Hardlight Circuit",    hi: "#67e8f9", lo: "#312e81", spec: "#e0f2fe" },
  { id: 15, slug: "as_mythic_ascendant",  name: "Mythic Ascendant",     hi: "#f472b6", lo: "#38bdf8", spec: "#fde047" }
];

function getWeaponSkinInfo(armor) {
  const wsId = armor && armor.weapon_skin !== undefined && armor.weapon_skin !== null
    ? Math.max(0, Math.min(15, Number(armor.weapon_skin) || 0))
    : 0;
  return WEAPON_SKINS[wsId] || WEAPON_SKINS[0];
}

function getArmorSkinInfo(armor) {
  const asId = armor && armor.armor_skin !== undefined && armor.armor_skin !== null
    ? Math.max(0, Math.min(15, Number(armor.armor_skin) || 0))
    : 0;
  return ARMOR_SKINS[asId] || ARMOR_SKINS[0];
}

function getNameplateTheme(rawNpId) {
  const npId = Math.max(0, Math.min(511, Number(rawNpId || 0)));
  if (npId >= 157 && npId <= 180) {
    const label = SEASON2_NP_NAMES[npId - 157] || `Reclaimer #${npId - 156}`;
    const isMythic = npId >= 173;
    return {
      id: npId,
      name: `[S2] ${label}`,
      bg: isMythic
        ? "linear-gradient(90deg, rgba(14,34,62,0.95), rgba(44,18,62,0.95))"
        : "linear-gradient(90deg, rgba(16,32,48,0.95), rgba(10,42,46,0.95))",
      border: isMythic ? "#38bdf8" : "#34d399",
      accent: isMythic ? "#67e8f9" : "#34d399",
      animated: false,
      img: `nameplates/np_${npId}.png?v=${COSMETICS_CACHE_VER}`
    };
  }
  if (npId >= 100 && npId <= 156) {
    const isTerminal = npId >= 147;
    const label = isTerminal
      ? `CE Terminal ${String(npId - 146).padStart(2, "0")}`
      : `CE Library #${String(npId - 99).padStart(2, "0")}`;
    return {
      id: npId,
      name: `[S1] ${label}`,
      bg: isTerminal
        ? "linear-gradient(90deg, rgba(10,36,58,0.95), rgba(18,54,84,0.95))"
        : "linear-gradient(90deg, rgba(24,34,46,0.95), rgba(46,32,12,0.95))",
      border: isTerminal ? "#38bdf8" : "#f5a623",
      accent: isTerminal ? "#38bdf8" : "#f5a623",
      animated: false,
      img: `nameplates/np_${npId}.png?v=${COSMETICS_CACHE_VER}`
    };
  }
  const animated = npId >= 10 && npId <= 15;
  const img = `nameplates/np_${String(npId).padStart(2, "0")}.png?v=${COSMETICS_CACHE_VER}`;
  if (npId < MCC_NAMEPLATE_THEMES.length) {
    const t = MCC_NAMEPLATE_THEMES[npId];
    return { id: npId, name: t.name, bg: t.bg, border: t.border, accent: t.border, animated, img };
  }
  if (npId >= 60 && npId < 84) {
    const fl = COUNTRY_FLAGS[npId - 60];
    return { id: npId, name: `Flag: ${fl.name}`, bg: `${fl.grad}`, border: "#72e2ff", accent: "#72e2ff", animated: false, img };
  }
  if (npId >= 56 && npId < 60) {
    const evColors = [
      ["Winter Contingency", "linear-gradient(90deg, rgba(14,42,72,0.95), rgba(24,58,88,0.95))", "#8ae8ff"],
      ["The Yappening", "linear-gradient(90deg, rgba(54,18,74,0.95), rgba(18,52,32,0.95))", "#ff90e8"],
      ["Outbreak Night", "linear-gradient(90deg, rgba(24,46,16,0.95), rgba(48,14,14,0.95))", "#7ee840"],
      ["Halo Anniversary Gold", "linear-gradient(90deg, rgba(64,46,12,0.95), rgba(16,24,40,0.95))", "#ffd850"]
    ];
    const e = evColors[npId - 56];
    return { id: npId, name: `[EVENT] ${e[0]}`, bg: e[1], border: e[2], accent: e[2], animated: false, img };
  }
  const wIdx = Math.floor((npId - 16) / 4);
  const tIdx = (npId - 16) % 4;
  const tiers = [
    ["Bronze", "rgba(56,34,18,0.94)", "#cd7f32"],
    ["Silver", "rgba(42,50,62,0.94)", "#d0dcea"],
    ["Gold", "rgba(62,48,14,0.94)", "#ffd040"],
    ["Platinum", "rgba(18,48,66,0.95)", "#72e2ff"]
  ];
  const tier = tiers[tIdx] || tiers[0];
  return {
    id: npId,
    name: `${WEAPON_MASTERY_NAMES[wIdx] || "Weapon"} (${tier[0]})`,
    bg: `linear-gradient(90deg, ${tier[1]}, rgba(8,13,24,0.95))`,
    border: tier[2],
    accent: tier[2],
    animated: false,
    img
  };
}

function buildNameplateBgStyle(np, scrimStrong = true) {
  if (np && np.img) {
    const a1 = scrimStrong ? "0.86" : "0.78";
    const a2 = scrimStrong ? "0.56" : "0.42";
    const a3 = scrimStrong ? "0.24" : "0.18";
    return `background-image:linear-gradient(90deg, rgba(6,13,26,${a1}) 0%, rgba(6,13,26,${a2}) 52%, rgba(6,13,26,${a3}) 100%), url('${np.img}');background-size:cover;background-position:center right;`;
  }
  return `background:${(np && np.bg) || "rgba(11,30,56,0.92)"};`;
}

function computeMccRankFromXp(xp, rawTour, rawRankInTour, rawRankName, rawTourName) {
  if (rawTour && rawRankInTour) {
    const t = Math.max(1, Math.min(11, Number(rawTour) || 1));
    const r = Math.max(1, Math.min(30, Number(rawRankInTour) || 1));
    return {
      tour: t,
      rank_in_tour: r,
      rank_name: rawRankName || MCC_RANK_NAMES[r - 1],
      tour_name: rawTourName || MCC_TOUR_NAMES[t - 1]
    };
  }
  let rem = Math.max(0, Number(xp || 0));
  for (let t = 0; t < 11; t++) {
    for (let r = 0; r < 30; r++) {
      const stepXp = MCC_TOUR_RANK_XP[t][r];
      if ((t === 10 && r === 29) || rem < stepXp) {
        return {
          tour: t + 1,
          rank_in_tour: r + 1,
          rank_name: rawRankName || MCC_RANK_NAMES[r],
          tour_name: rawTourName || MCC_TOUR_NAMES[t]
        };
      }
      rem -= stepXp;
    }
  }
  return {
    tour: 11,
    rank_in_tour: 30,
    rank_name: rawRankName || MCC_RANK_NAMES[29],
    tour_name: rawTourName || MCC_TOUR_NAMES[10]
  };
}

const H3_RANKED_NAMES = [
  "Recruit",
  "Apprentice", "Apprentice (Grade 2)",
  "Private", "Private (Grade 2)",
  "Corporal", "Corporal (Grade 2)",
  "Sergeant", "Sergeant (Grade 2)", "Sergeant (Grade 3)",
  "Gunnery Sergeant", "Gunnery Sergeant (Grade 2)", "Gunnery Sergeant (Grade 3)", "Master Sergeant",
  "Lieutenant", "Lieutenant (Grade 2)", "Lieutenant (Grade 3)", "First Lieutenant",
  "Captain", "Captain (Grade 2)", "Captain (Grade 3)", "Staff Captain",
  "Major", "Major (Grade 2)", "Major (Grade 3)", "Field Major",
  "Commander", "Commander (Grade 2)", "Commander (Grade 3)", "Strike Commander",
  "Colonel", "Colonel (Grade 2)", "Colonel (Grade 3)", "Force Colonel",
  "Brigadier", "Brigadier (Grade 2)", "Brigadier (Grade 3)", "Brigadier General",
  "General", "General (Grade 2)", "General (Grade 3)", "General (Grade 4)"
];

const H3_RANKED_MIN_POINTS = [
   0,
   2,  4,
   6,  8,
  10, 12,
  14, 16, 18,
  20, 22, 24, 26,
  28, 30, 32, 34,
  36, 38, 40, 42,
  44, 46, 48, 50,
  52, 54, 56, 60,
  62, 64, 68, 72,
  76, 80, 84, 88,
  90, 94, 98, 100
];

function computeH3RankedFromPoints(rawPoints = 0) {
  const pts = Math.max(0, Math.min(100, Math.floor(Number(rawPoints) || 0)));
  let idx = 0;
  for (let i = H3_RANKED_MIN_POINTS.length - 1; i >= 0; i--) {
    if (pts >= H3_RANKED_MIN_POINTS[i]) {
      idx = i;
      break;
    }
  }
  return {
    rank_index: idx,
    rank_name: H3_RANKED_NAMES[idx] || "Recruit",
    points: pts,
    next_rank_points: idx < 41 ? H3_RANKED_MIN_POINTS[idx + 1] : 100
  };
}

function renderMccRankIconSvg(tourNumber = 1, rankInTour = 1, size = 36) {
  const t = Math.max(1, Math.min(11, Number(tourNumber) || 1)) - 1;
  const r = Math.max(1, Math.min(30, Number(rankInTour) || 1)) - 1;
  const bgW = 30 * size;
  const bgH = 11 * size;
  const offX = r * size;
  const offY = t * size;
  const title = `${MCC_RANK_NAMES[r] || "Rookie"} — ${MCC_TOUR_NAMES[t] || "Tour 1"}`;
  return `<span class="mcc-rank-svg" role="img" aria-label="${title}" title="${title}" style="display:inline-block;width:${size}px;height:${size}px;min-width:${size}px;background-image:url('/mcc_ranks_sheet.png?v=5.20.1');background-repeat:no-repeat;background-size:${bgW}px ${bgH}px;background-position:-${offX}px -${offY}px;vertical-align:middle;flex-shrink:0;"></span>`;
}

function renderH3RankedIconSvg(rankIndex = 0, size = 36) {
  const idx = Math.max(0, Math.min(41, Number(rankIndex) || 0));
  const bgW = 42 * size;
  const bgH = size;
  const offX = idx * size;
  const title = `Halo 3 Ranked: ${H3_RANKED_NAMES[idx] || "Recruit"}`;
  return `<span class="mcc-rank-svg h3-ranked-svg" role="img" aria-label="${title}" title="${title}" style="display:inline-block;width:${size}px;height:${size}px;min-width:${size}px;background-image:url('/h3_ranked_sheet.png?v=5.20.1');background-repeat:no-repeat;background-size:${bgW}px ${bgH}px;background-position:-${offX}px 0px;vertical-align:middle;flex-shrink:0;"></span>`;
}

const s_emblemDataUrlCache = new Map();
const s_emblemAtlasState = { ready: false, fgData: null, fgW: 0, bgData: null, bgW: 0 };

function loadHalo3EmblemAtlases() {
  if (typeof document === "undefined" || typeof Image === "undefined") return;
  const loadOne = (url) => new Promise((resolve) => {
    const img = new Image();
    img.crossOrigin = "anonymous";
    img.onload = () => {
      const c = document.createElement("canvas");
      c.width = img.width;
      c.height = img.height;
      const x = c.getContext("2d");
      x.drawImage(img, 0, 0);
      resolve({ data: x.getImageData(0, 0, img.width, img.height).data, w: img.width });
    };
    img.onerror = () => resolve(null);
    img.src = url;
  });
  Promise.all([loadOne(`/emblems_fg_atlas.png?v=${COSMETICS_CACHE_VER}`), loadOne(`/emblems_bg_atlas.png?v=${COSMETICS_CACHE_VER}`)]).then(([fg, bg]) => {
    if (!fg || !bg) return;
    s_emblemAtlasState.fgData = fg.data;
    s_emblemAtlasState.fgW = fg.w;
    s_emblemAtlasState.bgData = bg.data;
    s_emblemAtlasState.bgW = bg.w;
    s_emblemAtlasState.ready = true;
    s_emblemDataUrlCache.clear();
    updateHeaderAuthUi();
    if (state.view === "home") renderHomeView();
    else if (state.view === "directory") renderDirectory();
    else if (state.view === "record") renderServiceRecord();
    else if (state.view === "comms") renderCommsView();
    else if (state.view === "locker") renderLockerView();
    if (state.commsDrawerOpen) renderCommsDrawer();
  });
}

function hexToRgb(hex) {
  const v = parseInt(String(hex || "#ececec").replace("#", ""), 16);
  return [(v >> 16) & 0xff, (v >> 8) & 0xff, v & 0xff];
}

function lerpRgb(c1, c2, t) {
  return [
    Math.round(c1[0] + (c2[0] - c1[0]) * t),
    Math.round(c1[1] + (c2[1] - c1[1]) * t),
    Math.round(c1[2] + (c2[2] - c1[2]) * t)
  ];
}

function mccPointInChevron(nx, ny, cy, width, thickness) {
  const ax = Math.abs(nx);
  if (ax > width) return false;
  const yTop = cy + ax * 0.65;
  return ny >= yTop && ny <= yTop + thickness;
}

function mccPointInStar(nx, ny, cx, cy, radius) {
  const dx = nx - cx;
  const dy = ny - cy;
  const ax = Math.abs(dx);
  const ay = Math.abs(dy);
  const dist = Math.hypot(dx, dy);
  if (dist > radius) return false;
  if (dist <= radius * 0.42) return true;
  if (ax < radius * 0.24 * (1.0 - ay / radius)) return true;
  if (ay < radius * 0.24 * (1.0 - ax / radius)) return true;
  if (dy > -radius * 0.15 && Math.abs(ax - ay * 0.85) < radius * 0.22 * (1.0 - dist / radius)) return true;
  return false;
}

function mccEvalEmblemBg(bgIndex, nx, ny) {
  const ax = Math.abs(nx);
  const ay = Math.abs(ny);
  const dist = Math.hypot(nx, ny);
  let d = 1.0;

  switch (bgIndex % 16) {
    case 0: // None
      return { hit: false, border: false };
    case 1: // Circle
      if (dist > 0.90) return { hit: false, border: false };
      return { hit: true, border: dist > 0.78 };
    case 2: { // Shield
      let maxX = 0.84;
      if (ny < -0.55) maxX = 0.84 - (-0.55 - ny) * 0.6;
      else if (ny > 0.15) maxX = 0.84 - (ny - 0.15) * 0.92;
      if (ny < -0.88 || ny > 0.92 || ax > maxX) return { hit: false, border: false };
      d = Math.min(maxX - ax, Math.min(ny + 0.88, 0.92 - ny));
      return { hit: true, border: d < 0.11 };
    }
    case 3: // Diamond
      d = 0.95 - (ax + ay);
      if (d < 0.0) return { hit: false, border: false };
      return { hit: true, border: d < 0.12 };
    case 4: // Hexagon
      d = Math.min(0.85 - ax, 1.00 - (ax * 0.55 + ay));
      if (d < 0.0) return { hit: false, border: false };
      return { hit: true, border: d < 0.10 };
    case 5: // Octagon
      d = Math.min(0.86 - Math.max(ax, ay), 1.20 - (ax + ay));
      if (d < 0.0) return { hit: false, border: false };
      return { hit: true, border: d < 0.10 };
    case 6: // Maltese Cross
      if ((ax <= 0.34 + ay * 0.25 && ay <= 0.88) || (ay <= 0.34 + ax * 0.25 && ax <= 0.88)) {
        return { hit: true, border: Math.max(ax, ay) > 0.78 };
      }
      return { hit: false, border: false };
    case 7: // Square
      if (ax > 0.82 || ay > 0.82) return { hit: false, border: false };
      return { hit: true, border: Math.max(ax, ay) > 0.72 };
    case 8: // Star
      if (mccPointInStar(nx, ny, 0, 0, 0.92)) return { hit: true, border: !mccPointInStar(nx, ny, 0, 0, 0.78) };
      return { hit: false, border: false };
    case 9: // Banner
      if (ax <= 0.74 && ny >= -0.88 && ny <= 0.88 - (0.35 - ax * 0.45)) {
        return { hit: true, border: ax > 0.64 || ny < -0.78 };
      }
      return { hit: false, border: false };
    case 10: // Chevron Plate
      if (ax <= 0.86 && ny >= -0.82 && ny <= 0.86 - ax * 0.55) {
        return { hit: true, border: ax > 0.76 || ny < -0.72 || ny > 0.76 - ax * 0.55 };
      }
      return { hit: false, border: false };
    case 11: // Oval
      d = (nx * nx) / (0.90 * 0.90) + (ny * ny) / (0.72 * 0.72);
      if (d > 1.0) return { hit: false, border: false };
      return { hit: true, border: d > 0.80 };
    case 12: // Cog Gear
      if (dist <= 0.74 || (dist <= 0.90 && (ax < 0.22 || ay < 0.22 || Math.abs(ax - ay) < 0.22))) {
        return { hit: true, border: dist > 0.64 };
      }
      return { hit: false, border: false };
    case 13: // Winged Crest
      if ((ax <= 0.88 && ny >= -0.50 - ax * 0.25 && ny <= 0.45 - ax * 0.35) || dist <= 0.60) {
        return { hit: true, border: dist > 0.50 && ax > 0.74 };
      }
      return { hit: false, border: false };
    case 14: // Forerunner Ring
      if (dist >= 0.40 && dist <= 0.90) return { hit: true, border: dist < 0.48 || dist > 0.82 };
      if (dist <= 0.90 && (ax <= 0.14 || ay <= 0.14)) return { hit: true, border: true };
      return { hit: false, border: false };
    case 15: // Mythic Laurel
    default:
      if (dist >= 0.62 && dist <= 0.90 && ny >= -0.78 && (ny <= 0.78 || ax >= 0.18)) {
        return { hit: true, border: dist > 0.81 || dist < 0.68 };
      }
      if (dist <= 0.66) return { hit: true, border: false };
      return { hit: false, border: false };
  }
}

function mccEvalEmblemFg(fgIndex, toggleSec, nx, ny) {
  const ax = Math.abs(nx);
  const ay = Math.abs(ny);
  const dist = Math.hypot(nx, ny);

  switch (fgIndex % 32) {
    case 0: // Mark V Helmet
      if (toggleSec && ax <= 0.36 && ny >= -0.18 && ny <= 0.08 && (ny >= -0.06 || ax >= 0.10)) return 2;
      if (toggleSec && ax <= 0.12 && ny >= -0.58 && ny <= -0.24) return 2;
      if (ax <= 0.46 && ny >= -0.48 && ny <= 0.46 && ax * 0.9 + ay * 0.8 <= 0.62) {
        if (ax <= 0.14 && ny >= 0.18 && ny <= 0.34) return toggleSec ? 2 : 0;
        return 1;
      }
      break;
    case 1: // Legendary Skull
      if (toggleSec && Math.abs(ax - ay) <= 0.09 && ax <= 0.62) return 2;
      if (Math.hypot(nx, ny + 0.08) <= 0.36 || (ax <= 0.20 && ny >= 0.14 && ny <= 0.44)) {
        if ((Math.abs(ax - 0.13) <= 0.07 && Math.abs(ny + 0.05) <= 0.07) || (ax <= 0.05 && Math.abs(ny - 0.10) <= 0.06)) return 0;
        return 1;
      }
      break;
    case 2: // Energy Swords
      if (toggleSec && Math.abs(ax - ay) <= 0.10 && ax <= 0.58) return 2;
      if (ax >= 0.04 && ax <= 0.24 - (ny + 0.55) * 0.14 && ny >= -0.60 && ny <= 0.52) return 1;
      break;
    case 3: // UNSC Eagle
      if (toggleSec && mccPointInStar(nx, ny, 0.0, -0.32, 0.20)) return 2;
      if (ax <= 0.60 && ny >= -0.18 - ax * 0.3 && ny <= 0.28 - ax * 0.4) return 1;
      if (ax <= 0.16 && ny >= -0.10 && ny <= 0.48) return 1;
      break;
    case 4: // Spartan Valkyrie
      if (ax <= 0.08 && ny >= -0.62 && ny <= 0.62) return 1;
      if (ax <= 0.28 && Math.abs(ny - 0.22) <= 0.07) return 1;
      if (toggleSec && ax >= 0.12 && ax <= 0.60 && ny >= -0.35 + (ax - 0.12) * 0.25 && ny <= 0.15 - (ax - 0.12) * 0.35) return 2;
      break;
    case 5: // Sangheili Crest
      if (toggleSec && dist >= 0.48 && dist <= 0.58 && ny <= 0.35) return 2;
      if ((ax <= 0.42 && Math.abs(ny + 0.10 + ax * 0.4) <= 0.09) || (ax <= 0.10 && ny >= -0.45 && ny <= 0.48)) return 1;
      break;
    case 6: // Biohazard
      if (toggleSec && dist >= 0.16 && dist <= 0.27) return 2;
      if ((Math.hypot(nx, ny + 0.26) <= 0.24 && Math.hypot(nx, ny + 0.34) > 0.14) ||
          (Math.hypot(ax - 0.24, ny - 0.16) <= 0.24 && Math.hypot(ax - 0.31, ny - 0.22) > 0.14)) return 1;
      break;
    case 7: // Radioactive
      if (dist <= 0.14) return 1;
      if (dist >= 0.20 && dist <= 0.56) {
        const ang = Math.atan2(ny, nx);
        if (Math.sin(ang * 3.0) > 0.35) return 1;
        if (toggleSec && Math.sin(ang * 3.0) < -0.75) return 2;
      }
      break;
    case 8: // 7th Column
      if (toggleSec && ax >= 0.18 && ax <= 0.54 && Math.abs(ny) <= 0.48) return 2;
      if (Math.abs(nx) <= 0.12 && ay <= 0.58) return 1;
      if (ax <= 0.36 && ny >= -0.58 && ny <= -0.40) return 1;
      break;
    case 9: // Crosshair
      if (dist >= 0.36 && dist <= 0.48) return 1;
      if (toggleSec && ((ax <= 0.05 && ay <= 0.62) || (ay <= 0.05 && ax <= 0.62))) return 2;
      if (dist <= 0.10) return 1;
      break;
    case 10: // ODST Drop Pod
      if (toggleSec && ax <= 0.16 && ny >= -0.64 && ny <= -0.28) return 2;
      if (ax <= 0.44 && ny >= -0.32 && ny <= 0.48 && ax + (ny > 0.1 ? (ny - 0.1) * 0.6 : 0.0) <= 0.50) {
        if (ax <= 0.32 && ny >= -0.14 && ny <= 0.08) return toggleSec ? 2 : 0;
        return 1;
      }
      break;
    case 11: // Dog Tags 117
      if (Math.abs(nx + 0.10) <= 0.24 && Math.abs(ny + 0.04) <= 0.38) return 1;
      if (toggleSec && Math.abs(nx - 0.12) <= 0.24 && Math.abs(ny - 0.08) <= 0.38) return 2;
      break;
    case 12: // Reclaimer
    case 24: // Marathon / Security
      if (dist >= 0.42 && dist <= 0.56) return 1;
      if (Math.hypot(nx, ny + 0.14) >= 0.14 && Math.hypot(nx, ny + 0.14) <= 0.26) return toggleSec ? 2 : 1;
      if (toggleSec && ax <= 0.06 && ny >= 0.10 && ny <= 0.54) return 2;
      break;
    case 13: // Lone Wolf
      if (toggleSec && dist >= 0.48 && dist <= 0.58) return 2;
      if (ax <= 0.36 - ny * 0.3 && ny >= -0.50 && ny <= 0.36) return 1;
      break;
    case 14: // King Slayer
      if (ax <= 0.48 && ny >= -0.24 && ny <= 0.36) {
        if (ny < 0.02 && (ax > 0.14 && ax < 0.34)) return 0;
        return 1;
      }
      if (toggleSec && ax <= 0.08 && ny >= -0.58 && ny <= 0.58) return 2;
      break;
    case 15: // Bulltrue
      if (toggleSec && dist >= 0.14 && dist <= 0.24 && ny >= 0.15) return 2;
      if (ax >= 0.20 && ax <= 0.58 && ny <= -0.05 && ny >= -0.55 && Math.abs(ax - 0.20 - (-0.05 - ny) * 0.75) <= 0.12) return 2;
      if (ax <= 0.34 - ny * 0.25 && ny >= -0.22 && ny <= 0.32) return 1;
      break;
    case 16: // Ninja
      if (dist <= 0.48 && (Math.abs(ny) <= 0.14 ? (toggleSec ? 2 : 0) : 1)) {
        if (Math.abs(ny) <= 0.14 && Math.abs(ax - 0.16) <= 0.06) return 2;
        return 1;
      }
      break;
    case 17: // UNSC Anchor
      if (ax <= 0.08 && ny >= -0.56 && ny <= 0.52) return 1;
      if (ax <= 0.32 && Math.abs(ny + 0.32) <= 0.07) return 1;
      if (toggleSec && dist >= 0.34 && dist <= 0.50 && ny >= 0.08) return 2;
      break;
    case 18: // Yin Yang
      if (dist <= 0.54) {
        if (Math.hypot(nx, ny + 0.26) <= 0.09) return 2;
        if (Math.hypot(nx, ny - 0.26) <= 0.09) return 1;
        if (Math.hypot(nx, ny + 0.26) <= 0.27) return 1;
        if (Math.hypot(nx, ny - 0.26) <= 0.27) return toggleSec ? 2 : 0;
        return nx < 0 ? 1 : (toggleSec ? 2 : 0);
      }
      break;
    case 19: // Flaming Skull
      if (toggleSec && dist <= 0.58 && ny < 0.0 && Math.abs(nx * 2.1) + (ny + 0.45) < 0.55) return 2;
      if (dist <= 0.36) return (Math.abs(ax - 0.12) <= 0.07 && Math.abs(ny + 0.04) <= 0.07) ? 0 : 1;
      break;
    case 20: // Laurel Sword
      if (ax <= 0.07 && ny >= -0.60 && ny <= 0.58) return 1;
      if (toggleSec && dist >= 0.42 && dist <= 0.56 && ax >= 0.18) return 2;
      break;
    case 21: // Traffic Cone
      if (ax <= 0.12 + (ny + 0.48) * 0.34 && ny >= -0.48 && ny <= 0.38) {
        return (toggleSec && Math.abs(ny) <= 0.11) ? 2 : 1;
      }
      if (ax <= 0.52 && ny >= 0.38 && ny <= 0.52) return 1;
      break;
    case 22: // Quantum Atom
      if (toggleSec && dist <= 0.16) return 2;
      if (Math.abs((nx * 0.7 + ny * 0.7) ** 2 * 3.5 + (nx * 0.7 - ny * 0.7) ** 2 - 0.32) <= 0.09) return 1;
      break;
    case 23: // Spartan Boot
      if ((nx >= -0.34 && nx <= 0.12 && ny >= -0.52 && ny <= 0.38) || (nx >= -0.34 && nx <= 0.48 && ny >= 0.14 && ny <= 0.44)) {
        return (toggleSec && ny >= 0.38) ? 2 : 1;
      }
      break;
    case 25: // Orbital Star
      if (mccPointInStar(nx, ny, 0, 0, 0.52)) return 1;
      if (toggleSec && dist >= 0.44 && dist <= 0.56 && Math.abs(ny + nx * 0.4) <= 0.12) return 2;
      break;
    case 26: // Katana
      if (Math.abs(nx - ny) <= 0.06 && ax <= 0.56) return 1;
      if (toggleSec && Math.abs(nx + ny + 0.36) <= 0.06 && ax <= 0.36) return 2;
      break;
    case 27: // ONI Skull
      if (ax <= 0.38 && ny >= -0.38 && ny <= 0.42) {
        if ((Math.abs(ax - 0.13) <= 0.08 && Math.abs(ny + 0.05) <= 0.08)) return 0;
        return 1;
      }
      if (toggleSec && ax >= 0.38 && ax <= 0.58 && ay <= 0.24) return 2;
      break;
    case 28: // Warthog Wheel
      if (dist >= 0.34 && dist <= 0.54) return 1;
      if (toggleSec && dist <= 0.16) return 2;
      if (dist <= 0.44 && (ax <= 0.06 || ay <= 0.06)) return 1;
      break;
    case 29: // MA5B Rifle
      if (nx >= -0.58 && nx <= 0.58 && ny >= -0.18 && ny <= 0.06) return 1;
      if (toggleSec && nx >= -0.34 && nx <= 0.14 && ny >= 0.06 && ny <= 0.28) return 2;
      break;
    case 30: // Plasma Grenade
      if (dist <= 0.42) {
        if (toggleSec && Math.abs(dist - 0.26) <= 0.06) return 2;
        return 1;
      }
      break;
    case 31: // Grunt Mask
    default:
      if (ax <= 0.36 && ny >= -0.26 && ny <= 0.44) {
        if (Math.abs(ax - 0.14) <= 0.07 && Math.abs(ny + 0.08) <= 0.07) return toggleSec ? 2 : 0;
        return 1;
      }
      if (toggleSec && ax <= 0.26 && ny >= -0.58 && ny <= -0.26) return 2;
      break;
  }
  return 0;
}

function renderCustomEmblemSvg(emblemData, size = 36) {
  const e = emblemData && typeof emblemData === "object"
    ? emblemData
    : { fg: 0, bg: 1, toggle: 1, c1: 11, c2: 0, c3: 3 };
  const fgIdx = Math.abs(Number(e.fg ?? e.foreground ?? 0)) % 196;
  const bgIdx = Math.abs(Number(e.bg ?? e.background ?? 1)) % 16;
  const toggle = Number(e.toggle ?? e.secondary_layer ?? e.secondary_toggle ?? 1) !== 0;
  const c1Idx = Math.abs(Number(e.c1 ?? e.primary_color ?? 11)) % 18;
  const c2Idx = Math.abs(Number(e.c2 ?? e.secondary_color ?? 0)) % 18;
  const c3Idx = Math.abs(Number(e.c3 ?? e.background_color ?? 3)) % 18;
  const cacheKey = `${fgIdx}_${bgIdx}_${toggle ? 1 : 0}_${c1Idx}_${c2Idx}_${c3Idx}_${s_emblemAtlasState.ready ? "a" : "f"}`;

  let dataUrl = s_emblemDataUrlCache.get(cacheKey);
  if (!dataUrl && typeof document !== "undefined") {
    const colPri = hexToRgb(HALO_EMBLEM_COLORS[c1Idx]);
    const colSec = hexToRgb(HALO_EMBLEM_COLORS[c2Idx]);
    const colBg = hexToRgb(HALO_EMBLEM_COLORS[c3Idx]);

    if (s_emblemAtlasState.ready) {
      const tile = 64;
      const canvas = document.createElement("canvas");
      canvas.width = tile;
      canvas.height = tile;
      const ctx = canvas.getContext("2d");
      if (ctx) {
        const imgData = ctx.createImageData(tile, tile);
        const out = imgData.data;
        const fgD = s_emblemAtlasState.fgData, fgW = s_emblemAtlasState.fgW;
        const bgD = s_emblemAtlasState.bgData, bgW = s_emblemAtlasState.bgW;
        const fgCols = Math.max(1, Math.floor(fgW / tile));
        const fgOx = (fgIdx % fgCols) * tile, fgOy = Math.floor(fgIdx / fgCols) * tile;
        const bgOx = (bgIdx % 4) * tile, bgOy = Math.floor(bgIdx / 4) * tile;

        for (let py = 0; py < tile; py++) {
          for (let px = 0; px < tile; px++) {
            let or = 0, og = 0, ob = 0, oa = 0;
            if (bgIdx > 0) {
              const bo = ((bgOy + py) * bgW + (bgOx + px)) * 4;
              const ba = bgD[bo], blum = bgD[bo + 1];
              if (ba > 0) {
                oa = ba / 255.0;
                if (blum <= 24) { or = 6; og = 10; ob = 18; }
                else if (blum <= 165) {
                  const sh = blum / 148.0;
                  or = Math.min(255, colBg[0] * sh);
                  og = Math.min(255, colBg[1] * sh);
                  ob = Math.min(255, colBg[2] * sh);
                } else {
                  const st = (blum - 165) / 90.0;
                  const br = Math.min(255, colBg[0] * 1.12);
                  const bg = Math.min(255, colBg[1] * 1.12);
                  const bb = Math.min(255, colBg[2] * 1.12);
                  or = br + (255 - br) * st * 0.85;
                  og = bg + (255 - bg) * st * 0.85;
                  ob = bb + (255 - bb) * st * 0.85;
                }
              }
            }
            if (px >= 1 && py >= 2) {
              const so = ((fgOy + py - 2) * fgW + (fgOx + px - 1)) * 4;
              const sb0 = fgD[so], scls = sb0 >> 6, sa6 = sb0 & 63;
              if (scls !== 0 && (toggle || scls !== 2) && sa6 > 0) {
                const sha = (sa6 / 63.0) * 0.55;
                or *= (1.0 - sha); og *= (1.0 - sha); ob *= (1.0 - sha);
                if (bgIdx === 0 && oa < sha) { oa = sha; or = 4; og = 8; ob = 16; }
              }
            }
            const fo = ((fgOy + py) * fgW + (fgOx + px)) * 4;
            const b0 = fgD[fo], lum = fgD[fo + 1], cls = b0 >> 6, a6 = b0 & 63;
            if (cls !== 0 && (toggle || cls !== 2) && a6 > 0) {
              const fa = a6 / 63.0, flum = lum / 255.0;
              let fr, fgC, fb;
              if (cls === 3) { fr = 8; fgC = 12; fb = 20; }
              else if (cls === 2) {
                const sh = 0.28 + 0.72 * flum;
                const spec = flum > 0.88 ? (flum - 0.88) * 1.4 * 255 : 0;
                fr = Math.min(255, colSec[0] * sh + spec);
                fgC = Math.min(255, colSec[1] * sh + spec);
                fb = Math.min(255, colSec[2] * sh + spec);
              } else {
                const sh = 0.22 + 0.78 * flum;
                const spec = flum > 0.90 ? (flum - 0.90) * 1.6 * 255 : 0;
                fr = Math.min(255, colPri[0] * sh + spec);
                fgC = Math.min(255, colPri[1] * sh + spec);
                fb = Math.min(255, colPri[2] * sh + spec);
              }
              const combA = fa + oa * (1.0 - fa);
              if (combA > 0.001) {
                or = (fr * fa + or * oa * (1.0 - fa)) / combA;
                og = (fgC * fa + og * oa * (1.0 - fa)) / combA;
                ob = (fb * fa + ob * oa * (1.0 - fa)) / combA;
              }
              oa = combA;
            }
            const di = (py * tile + px) * 4;
            if (oa >= 0.01) {
              out[di] = Math.round(or);
              out[di + 1] = Math.round(og);
              out[di + 2] = Math.round(ob);
              out[di + 3] = Math.round(Math.min(1, oa) * 255);
            }
          }
        }
        ctx.putImageData(imgData, 0, 0);
        dataUrl = canvas.toDataURL("image/png");
        s_emblemDataUrlCache.set(cacheKey, dataUrl);
      }
    } else {
      const dim = 64;
      const canvas = document.createElement("canvas");
      canvas.width = dim;
      canvas.height = dim;
      const ctx = canvas.getContext("2d");
      if (ctx) {
        const imgData = ctx.createImageData(dim, dim);
        const data = imgData.data;
        const colBgDark = lerpRgb(colBg, [8, 12, 20], 0.45);
        const colBgBorder = lerpRgb(colBg, [255, 255, 255], 0.35);
        const invHalf = 2.0 / dim;
        for (let py = 0; py < dim; py++) {
          const gradT = py / (dim - 1);
          const bgFill = lerpRgb(colBg, colBgDark, gradT);
          for (let px = 0; px < dim; px++) {
            const nx = (px + 0.5) * invHalf - 1.0, ny = (py + 0.5) * invHalf - 1.0;
            let pcol = null;
            const fgLayer = mccEvalEmblemFg(fgIdx, toggle, nx, ny);
            if (fgLayer === 1) pcol = colPri;
            else if (fgLayer === 2 && toggle) pcol = colSec;
            else {
              const bgRes = mccEvalEmblemBg(bgIdx, nx, ny);
              if (bgRes.hit) pcol = bgRes.border ? colBgBorder : bgFill;
            }
            if (pcol) {
              const off = (py * dim + px) * 4;
              data[off] = pcol[0]; data[off + 1] = pcol[1]; data[off + 2] = pcol[2]; data[off + 3] = 255;
            }
          }
        }
        ctx.putImageData(imgData, 0, 0);
        dataUrl = canvas.toDataURL("image/png");
        s_emblemDataUrlCache.set(cacheKey, dataUrl);
      }
    }
  }

  return `<img class="mcc-emblem-svg" src="${dataUrl || ""}" width="${size}" height="${size}" alt="Custom Spartan Emblem" style="display:inline-block;width:${size}px;height:${size}px;min-width:${size}px;vertical-align:middle;flex-shrink:0;" />`;
}


const STORAGE_ACCOUNTS_KEY = "halostats_genesis_accounts_v2";
const STORAGE_SESSION_KEY = "halostats_genesis_session_v2";
const STORAGE_DEVICE_RECORDS_KEY = "halostats_genesis_devices_v2";

let state = {
  view: "home",
  suiteGame: "all",
  commsRoom: "global",
  mode: "firefight",
  mapFilter: "all",
  mpGametypeFilter: "all",
  sortMetric: "primary",
  showFlagged: false,
  srTab: "overview",
  showPrivateCombat: false,
  compareOpen: false,
  compareTargetId: "",
  medalMode: "camp_ff",
  medalCat: "all",
  achCat: "all",
  challengeCatFilter: "all",
  challengePoolQuery: "",
  rawPlayers: [],
  accounts: [],
  presenceByPlayer: {},
  socialData: {
    friends: [],
    incoming_requests: [],
    outgoing_requests: [],
    online_players: [],
    chat_messages: [],
    unread_counts: {}
  },
  liveEvents: [],
  liveLobbies: [],
  liveLfg: [],
  lobbyFilter: "all",
  fireteamParty: null,
  cloudSaves: [],
  cloudSavesLoaded: false,
  cloudSavesError: "",
  liteManifest: null,
  commsDrawerOpen: false,
  cmdPaletteOpen: false,
  cmdQuery: "",
  cmdSelectedIdx: 0,
  fileshareItems: [],
  fileshareFilter: "all",
  assetPacksData: {
    packs: [],
    subscribed_ids: [],
    my_submissions: [],
    pending_packs: [],
    is_admin: false
  },
  overlayThemesData: {
    themes: [],
    installed_ids: [],
    my_submissions: [],
    pending_themes: [],
    is_admin: false
  },
  workshopSub: "packs",
  currentAccount: null,
  sessionToken: "",
  activePlayer: null,
  pendingChallenge: null,
  legacyRegisterMode: false,
  locker: {
    loaded: false,
    loading: false,
    cat: "emblems",
    seasonFilter: "all",
    search: "",
    seasons: [],
    catalog: [],
    wallet: { credits_balance: 0, lifetime_earned: 0, lifetime_spent: 0 },
    unlockedIds: new Set(),
    unlockedNpIds: new Set(),
    unlockedEmblemIds: new Set(),
    unlockedVisorIds: new Set(),
    unlockedFxIds: new Set(),
    unlockedWskinIds: new Set(),
    unlockedAskinIds: new Set(),
    equipped: null,
    cosmetics_rev: 0,
    draft: {
      fg: 0, bg: 1, toggle: 1, c1: 11, c2: 0, c3: 3, nameplate: 0,
      species: 0, elite_preset: 0, spartan_preset: 0,
      armor_primary: 10, armor_secondary: 5, armor_visor: 5,
      armor_regions: [0, 0, 0, 0, 0, 0, 0, 0],
      visor_style: 0, armor_fx: 0, weapon_skin: 0, armor_skin: 0,
      clan_tag: "", country_idx: 0
    },
    dirty: false,
    saving: false
  }
};

function formatNumber(n) {
  return Number(n || 0).toLocaleString("en-US");
}

function formatDuration(totalSeconds) {
  const s = Math.max(0, Math.floor(Number(totalSeconds || 0)));
  const hrs = Math.floor(s / 3600);
  const mins = Math.floor((s % 3600) / 60);
  return `${hrs}h ${mins}m`;
}

function formatClockSeconds(totalSeconds) {
  const s = Math.max(0, Math.floor(Number(totalSeconds || 0)));
  const mins = Math.floor(s / 60);
  const rem = s % 60;
  return `${mins}m ${String(rem).padStart(2, "0")}s`;
}

function computeKdText(kills, deaths) {
  const k = Math.max(0, Number(kills || 0));
  const d = Math.max(0, Number(deaths || 0));
  if (d <= 0) return k > 0 ? k.toFixed(2) : "0.00";
  return (k / d).toFixed(2);
}

function getTotalCampFfMedals(player) {
  if (!player) return 0;
  if (Array.isArray(player.medals)) {
    const sum = player.medals.reduce((acc, v) => acc + (Number(v) || 0), 0);
    if (sum > 0) return sum;
  }
  return Number(player.firefight?.medals_total || 0);
}

function getTotalMpMedals(player) {
  if (!player) return 0;
  if (Array.isArray(player.mp_medals)) {
    const sum = player.mp_medals.reduce((acc, v) => acc + (Number(v) || 0), 0);
    if (sum > 0) return sum;
  }
  return Number(player.multiplayer?.medals_total || 0);
}

function getTotalMedals(player, mode = state.mode) {
  if (mode === "multiplayer" || mode === "ranked" || mode === "custom") {
    const mp = getTotalMpMedals(player);
    return mode === "custom" ? Number(player?.custom_social?.medals || mp) : mp;
  }
  return getTotalCampFfMedals(player);
}

function getCombinedCareerHours(player) {
  const sec = Number(player?.total_seconds || 0);
  return (sec / 3600).toFixed(1) + "h";
}

function showToast(msg, isError = false) {
  const el = document.getElementById("toastEl");
  if (!el) return;
  el.textContent = msg;
  el.style.borderColor = isError ? "#fb7185" : "#34d399";
  el.classList.remove("hidden");
  clearTimeout(window.__haloToastTimer);
  window.__haloToastTimer = setTimeout(() => el.classList.add("hidden"), 3800);
}

function loadLocalPersistence() {
  try {
    const savedAccs = JSON.parse(localStorage.getItem(STORAGE_ACCOUNTS_KEY) || "[]");
    if (Array.isArray(savedAccs)) state.accounts = savedAccs;
    const savedDevices = JSON.parse(localStorage.getItem(STORAGE_DEVICE_RECORDS_KEY) || "[]");
    if (Array.isArray(savedDevices)) {
      savedDevices.forEach((raw) => upsertRawPlayer(normalizePlayerPayload(raw), false));
    }
    const savedSession = JSON.parse(localStorage.getItem(STORAGE_SESSION_KEY) || "null");
    if (savedSession && savedSession.token && savedSession.account) {
      state.currentAccount = savedSession.account;
      state.sessionToken = savedSession.token;
    }
  } catch (_) {}
}

function saveLocalPersistence() {
  try {
    localStorage.setItem(STORAGE_ACCOUNTS_KEY, JSON.stringify(state.accounts));
    const navModBtn = document.getElementById("navAdminModBtn");
  const isAdminAcc = Boolean(state.currentAccount && state.sessionToken && state.currentAccount.is_admin);
  navModBtn?.classList.toggle("hidden", !isAdminAcc);

  if (state.currentAccount && state.sessionToken) {
      localStorage.setItem(
        STORAGE_SESSION_KEY,
        JSON.stringify({ account: state.currentAccount, token: state.sessionToken })
      );
    } else {
      localStorage.removeItem(STORAGE_SESSION_KEY);
    }
  } catch (_) {}
}

function parseMedalArray(rawMedals, fallbackCounts) {
  if (Array.isArray(rawMedals)) {
    const arr = rawMedals.slice(0, 38).map((v) => Number(v || 0));
    while (arr.length < 38) arr.push(0);
    return arr;
  }
  if (rawMedals && typeof rawMedals === "object") {
    const keys = Object.keys(rawMedals);
    const arr = new Array(38).fill(0);
    for (let i = 0; i < Math.min(38, keys.length); i++) {
      arr[i] = Number(rawMedals[keys[i]] || 0);
    }
    return arr;
  }
  if (Array.isArray(fallbackCounts)) {
    const arr = fallbackCounts.slice(0, 38).map((v) => Number(v || 0));
    while (arr.length < 38) arr.push(0);
    return arr;
  }
  return new Array(38).fill(0);
}

function normalizeGametypeObj(gt) {
  const src = gt && typeof gt === "object" ? gt : {};
  return {
    matches: Number(src.matches || 0),
    wins: Number(src.wins || 0),
    assists: Number(src.assists || 0),
    score: Number(src.score || 0),
    modified_matches: Number(src.modified_matches || 0),
    play_seconds: Number(src.play_seconds || 0),
    obj_primary: Number(src.obj_primary || 0),
    obj_secondary: Number(src.obj_secondary || 0),
    sprees: Number(src.sprees || 0)
  };
}

function normalizePlayerPayload(raw) {
  if (!raw || typeof raw !== "object") return null;
  const c = raw.career || raw;
  const medals = parseMedalArray(raw.medals, c.medal_counts);
  const mpMedals = parseMedalArray(raw.mp_medals, c.mp_medal_counts);

  const playerId = String(raw.device_id || raw.player_id || "0000000000000000").toUpperCase();
  const gamertag = raw.gamertag || raw.profile_name || raw.player_name || `Spartan (${playerId.slice(0, 8)})`;
  const ffScore = Number(raw.firefight?.score ?? c.total_score ?? raw.score ?? 0);
  const ffSets = Number(raw.firefight?.sets ?? c.total_sets_completed ?? raw.sets_completed ?? 0);
  const ffWaves = Number(raw.firefight?.waves ?? c.total_waves_cleared ?? raw.waves_completed ?? 0);
  const ffMatches = Number(raw.firefight?.matches ?? c.ff_matches ?? c.total_matches ?? 0);
  const careerXp = Number(raw.career_xp ?? c.career_xp ?? raw.mcc_xp ?? (ffScore + ffSets * 1000));

  const rawRankedPts = raw.ranked?.points !== undefined
    ? Number(raw.ranked.points)
    : raw.ranked_points !== undefined
    ? Number(raw.ranked_points)
    : c.ranked_points !== undefined
    ? Number(c.ranked_points)
    : (Number(c.ranked_csr || 0) > 0 && Number(c.ranked_csr || 0) <= 100 ? Number(c.ranked_csr) : 0);
  const h3RankedInfo = computeH3RankedFromPoints(rawRankedPts);
  const rankedMatches = Number(raw.ranked?.matches ?? c.ranked_matches ?? 0);
  const rankedWins = Number(raw.ranked?.wins ?? raw.ranked_wins ?? c.ranked_wins ?? 0);
  const rankedLosses = Number(raw.ranked?.losses ?? raw.ranked_losses ?? c.ranked_losses ?? 0);
  const rankedDraws = Number(raw.ranked?.draws ?? raw.ranked_draws ?? c.ranked_draws ?? 0);

  const achData = computeAchievementStats(raw.achievements, raw.achievements_lo ?? c.achievements_lo, raw.achievements_hi ?? c.achievements_hi);
  const mapList = Array.isArray(raw.map_records)
    ? raw.map_records
    : Array.isArray(raw.maps)
    ? raw.maps.map((m) => ({
        map: m.map,
        best_score: Number(m.best_score || 0),
        best_set: Number(m.best_set || 0),
        best_round: Number(m.best_round || 0),
        best_wave: Number(m.best_wave || 0),
        best_kills: Number(m.best_kills || m.best_medals || 0)
      }))
    : [];

  const campaignMapNames = new Set(["a10", "a30", "a50", "b30", "b40", "c10", "c20", "c40", "d20", "d40"]);
  const campaignMaps = mapList.filter(
    (m) => campaignMapNames.has(String(m.map || "").toLowerCase()) && Number(m.best_set || 0) === 0
  );
  const campaignScoreTotal = campaignMaps.reduce((acc, m) => acc + Number(m.best_score || 0), 0);

  const rkInfo = computeMccRankFromXp(
    careerXp,
    raw.mcc_tour ?? c.mcc_tour,
    raw.mcc_rank_in_tour ?? raw.mcc_rank ?? c.mcc_rank_in_tour ?? c.mcc_rank,
    raw.mcc_rank_name ?? c.mcc_rank_name,
    raw.mcc_tour_name ?? c.mcc_tour_name
  );
  const armorColor = Number(raw.armor_color ?? c.armor_color ?? 6);
  const emblemData =
    raw.emblem && typeof raw.emblem === "object"
      ? raw.emblem
      : raw.emblem_data && typeof raw.emblem_data === "object"
      ? raw.emblem_data
      : { fg: 0, bg: 1, toggle: 1, c1: armorColor, c2: 0, c3: 3 };

  const rawGt = raw.gametypes && typeof raw.gametypes === "object" ? raw.gametypes : {};
  const gametypes = {
    ctf: normalizeGametypeObj(rawGt.ctf),
    slayer: normalizeGametypeObj(rawGt.slayer),
    oddball: normalizeGametypeObj(rawGt.oddball),
    koth: normalizeGametypeObj(rawGt.koth),
    race: normalizeGametypeObj(rawGt.race)
  };
  const customSocial = normalizeGametypeObj(raw.custom_social || rawGt.custom);

  const mpMatches = Number(raw.multiplayer?.matches ?? c.mp_matches ?? 0);
  const mpScore = Number(raw.multiplayer?.score ?? c.mp_score ?? 0);
  const mpAssists = Number(raw.multiplayer?.assists ?? c.mp_assists ?? 0);
  const ffAssists = Number(raw.firefight?.assists ?? c.ff_assists ?? c.total_assists ?? 0);
  const totalSeconds = Number(c.total_seconds ?? raw.duration_seconds ?? raw.total_seconds ?? 0);
  const ffSeconds = Number(c.ff_seconds ?? Math.max(0, totalSeconds - Number(c.mp_seconds || 0) - Number(c.ranked_seconds || 0)));
  const mpSeconds = Number(c.mp_seconds ?? 0);
  const rankedSeconds = Number(c.ranked_seconds ?? 0);

  const isOwner = Boolean(raw.is_owner);
  const priv = raw.private_combat && typeof raw.private_combat === "object" ? raw.private_combat : null;

  return {
    player_id: playerId,
    gamertag,
    emblem: typeof raw.emblem === "string" ? raw.emblem : gamertag.slice(0, 4).toUpperCase(),
    emblem_data: emblemData,
    armor_color: armorColor,
    nameplate_id: Number(emblemData?.nameplate ?? raw.nameplate_id ?? c.nameplate_id ?? 0),
    mcc_tour: rkInfo.tour,
    mcc_rank_in_tour: rkInfo.rank_in_tour,
    mcc_rank_name: rkInfo.rank_name,
    mcc_tour_name: rkInfo.tour_name,
    rank_tier: `${String(rkInfo.rank_name).toUpperCase()} (${rkInfo.tour_name})`,
    csr: h3RankedInfo.points,
    mcc_xp: careerXp,
    career_xp: careerXp,
    total_seconds: totalSeconds,
    game_profiles: (raw.game_profiles && typeof raw.game_profiles === "object") ? raw.game_profiles : {
      faberce: { game_id: "faberce", gamerscore: Number(achData.achievement_score || 0), stats: {} },
      openforge: { game_id: "openforge", gamerscore: 0, stats: {} },
      spv3: { game_id: "spv3", gamerscore: 0, stats: {} },
      stubbs: { game_id: "stubbs", gamerscore: 0, stats: {} }
    },
    combined_gamerscore: Number(raw.combined_gamerscore ?? achData.achievement_score ?? 0),
    cross_game_pinned: Array.isArray(raw.cross_game_pinned) ? raw.cross_game_pinned : [],
    ...achData,
    firefight: {
      matches: ffMatches,
      sets: ffSets,
      waves: ffWaves,
      score: ffScore,
      assists: ffAssists,
      seconds: ffSeconds,
      best_spree: Number(raw.firefight?.best_spree ?? c.best_kill_spree ?? 0),
      medals_total: Number(c.total_medals || 0)
    },
    campaign: raw.campaign || {
      missions: Math.max(campaignMaps.length, Math.min(10, achData.achievements_unlocked)),
      legendary_clears: achData.achievements && achData.achievements.camp_legendary ? 10 : campaignMaps.length,
      score: campaignScoreTotal,
      best_time: "--:--",
      skulls_max: Number(raw.skulls_unlocked_count || 0)
    },
    multiplayer: {
      matches: mpMatches,
      score: mpScore,
      assists: mpAssists,
      seconds: mpSeconds,
      medals_total: Number(c.mp_total_medals || 0)
    },
    ranked: {
      matches: rankedMatches,
      wins: rankedWins,
      losses: rankedLosses,
      draws: rankedDraws,
      points: h3RankedInfo.points,
      next_points: h3RankedInfo.next_rank_points,
      rank_index: h3RankedInfo.rank_index,
      rank_name: h3RankedInfo.rank_name,
      csr: h3RankedInfo.points,
      tier: h3RankedInfo.rank_name.toUpperCase(),
      seconds: rankedSeconds
    },
    medals,
    mp_medals: mpMedals,
    map_records: mapList,
    country_code_idx: Number(raw.country_code_idx ?? c.country_code_idx ?? 0),
    friend_code: String(raw.friend_code || `FBR-${playerId.slice(0, 4)}`),
    ed25519_pubkey: String(raw.ed25519_pubkey || ""),
    visibility: String(raw.visibility || "public").toLowerCase(),
    reset_epoch: Number(raw.reset_epoch ?? c.reset_epoch ?? 0),
    is_owner: isOwner,
    private_combat: priv,
    armor_loadout: (raw.armor_loadout && typeof raw.armor_loadout === "object")
      ? raw.armor_loadout
      : { species: 0, elite_preset: 0, spartan_preset: 0, primary_color: armorColor, secondary_color: 0, visor_color: 4, regions: [0, 0, 0, 0, 0, 0, 0, 0] },
    weapon_kills: Array.isArray(raw.weapon_kills || c.weapon_kills)
      ? (raw.weapon_kills || c.weapon_kills).slice(0, 10).map((x) => Number(x || 0))
      : new Array(10).fill(0),
    pinned_achievements: Array.isArray(raw.pinned_achievements) ? raw.pinned_achievements.slice(0, 4) : [0, 1, 2, 3],
    camp_missions: Array.isArray(raw.camp_missions) ? raw.camp_missions.slice(0, 10) : [],
    recent_matches: Array.isArray(raw.recent_matches) ? raw.recent_matches.slice(0, 16) : [],
    unlocked_events: Array.isArray(raw.unlocked_events) ? raw.unlocked_events : [],
    gametypes,
    custom_social: customSocial,
    challenges: raw.challenges && typeof raw.challenges === "object"
      ? raw.challenges
      : { day_id: 0, week_id: 0, total_completed: 0, daily: [], weekly: [] },
    trust_tier: String(raw.trust_tier || "legacy"),
    integrity_flags: Array.isArray(raw.integrity_flags) ? raw.integrity_flags : []
  };
}

function upsertRawPlayer(normalized) {
  if (!normalized) return;
  const idx = state.rawPlayers.findIndex(
    (p) => p.player_id.toUpperCase() === normalized.player_id.toUpperCase()
  );
  if (idx >= 0) state.rawPlayers[idx] = normalized;
  else state.rawPlayers.push(normalized);
}

function isPlayerOwnedBySession(player) {
  if (!player) return false;
  if (player.is_owner === true) return true;
  if (!state.currentAccount) return false;
  const pid = String(player.player_id || "").toUpperCase();
  const devs = state.currentAccount.linked_devices || [];
  if (devs.some((d) => String(d.device_id || "").toUpperCase() === pid)) return true;
  if (
    state.currentAccount.ed25519_pubkey &&
    player.ed25519_pubkey &&
    state.currentAccount.ed25519_pubkey.toLowerCase() === player.ed25519_pubkey.toLowerCase()
  ) {
    return true;
  }
  return false;
}

function getDisplayPlayers() {
  const query = (document.getElementById("playerSearchInput")?.value || "").trim().toLowerCase();
  const mapFilter = state.mapFilter;
  let list = state.rawPlayers.filter((p) => {
    if (!state.showFlagged && p.trust_tier === "flagged") return false;
    if (query) {
      const matchTag = String(p.gamertag || "").toLowerCase().includes(query);
      const matchId = String(p.player_id || "").toLowerCase().includes(query);
      const matchFbr = String(p.friend_code || "").toLowerCase().includes(query);
      const matchKey = String(p.ed25519_pubkey || "").toLowerCase().includes(query);
      if (!matchTag && !matchId && !matchFbr && !matchKey) return false;
    }
    if (mapFilter !== "all" && state.mode === "firefight") {
      const hasMap = (p.map_records || []).some((m) => String(m.map || "").toLowerCase() === mapFilter);
      if (!hasMap && p.firefight.matches > 0) return false;
    }
    return true;
  });

  const metric = state.sortMetric;
  list.sort((a, b) => {
    if (metric === "time") return Number(b.total_seconds || 0) - Number(a.total_seconds || 0);
    if (metric === "matches") {
      if (state.mode === "multiplayer") return Number(b.multiplayer.matches || 0) - Number(a.multiplayer.matches || 0);
      if (state.mode === "custom") return Number(b.custom_social.matches || 0) - Number(a.custom_social.matches || 0);
      if (state.mode === "ranked") return Number(b.ranked.matches || 0) - Number(a.ranked.matches || 0);
      return Number(b.firefight.matches || 0) - Number(a.firefight.matches || 0);
    }
    if (metric === "medals") return getTotalMedals(b, state.mode) - getTotalMedals(a, state.mode);
    if (metric === "achievements") return Number(b.achievement_score || 0) - Number(a.achievement_score || 0);

    // Primary mode metric
    if (state.mode === "campaign") {
      return Number(b.campaign.score || 0) - Number(a.campaign.score || 0);
    }
    if (state.mode === "multiplayer") {
      if (state.mpGametypeFilter !== "all") {
        const ga = a.gametypes?.[state.mpGametypeFilter] || {};
        const gb = b.gametypes?.[state.mpGametypeFilter] || {};
        const diffObj = Number(gb.obj_primary || gb.score || 0) - Number(ga.obj_primary || ga.score || 0);
        if (diffObj !== 0) return diffObj;
        return Number(gb.matches || 0) - Number(ga.matches || 0);
      }
      return Number(b.multiplayer.score || 0) - Number(a.multiplayer.score || 0) ||
        Number(b.multiplayer.matches || 0) - Number(a.multiplayer.matches || 0);
    }
    if (state.mode === "custom") {
      return Number(b.custom_social.matches || 0) - Number(a.custom_social.matches || 0);
    }
    if (state.mode === "ranked") {
      return Number(b.ranked.points || 0) - Number(a.ranked.points || 0) ||
        Number(b.ranked.wins || 0) - Number(a.ranked.wins || 0);
    }
    return Number(b.firefight.score || 0) - Number(a.firefight.score || 0);
  });

  return list;
}

function getPresenceFor(player) {
  return state.presenceByPlayer[String(player?.player_id || "").toUpperCase()] || null;
}

function presenceDotClass(pres) {
  if (!pres || !pres.online) return "";
  return String(pres.status || "online").toLowerCase() === "away" ? "away" : "on";
}

function buildSpartanCellHtml(p) {
  const np = getNameplateTheme(p.nameplate_id || 0);
  const pres = getPresenceFor(p);
  const isOnline = Boolean(pres && pres.online);
  const dotCls = presenceDotClass(pres);
  const isAway = dotCls === "away";
  const country = COUNTRY_FLAGS[p.country_code_idx || 0] || COUNTRY_FLAGS[0];
  const emblemHtml = renderCustomEmblemSvg(p.emblem_data, 34);
  const keyBadge = p.ed25519_pubkey
    ? `<span class="key-badge" title="${escapeHtml(p.ed25519_pubkey)}">KEY</span>`
    : "";
  const subText = isOnline
    ? `${isAway ? "Away • " : ""}${escapeHtml(pres.activity || pres.map_name || "In Game")} • ${escapeHtml(country.code)}`
    : `${escapeHtml(p.friend_code)} • ${escapeHtml(p.rank_tier)}`;

  return `
    <div class="spartan-card ${np.animated ? "np-animated" : ""}" style="${buildNameplateBgStyle(np, true)}border:1px solid ${np.border}55;border-left:3px solid ${np.accent};">
      <div class="spartan-card-left">
        ${emblemHtml}
        <div class="spartan-names">
          <div class="spartan-name-line">
            <span class="dot-live ${dotCls}" title="${isAway ? "Away" : isOnline ? "Online" : "Offline"}"></span>
            <span>${escapeHtml(p.gamertag)}</span>
            ${keyBadge}
          </div>
          <div class="spartan-sub-line">${subText}</div>
        </div>
      </div>
      <span class="row-hover-cue">VIEW &rarr;</span>
    </div>
  `;
}

function renderSummaryKpis() {
  const visible = state.rawPlayers.filter((p) => state.showFlagged || p.trust_tier !== "flagged");
  const totalHours = visible.reduce((sum, p) => sum + Number(p.total_seconds || 0) / 3600, 0);
  const rankedCount = visible.filter((p) => Number(p.ranked?.matches || 0) > 0 || Number(p.ranked?.points || 0) > 0).length;
  const presOnlineCount = Object.values(state.presenceByPlayer).filter((x) => x && x.online).length;
  const onlineCount = Math.max(presOnlineCount, Number(state.socialData.online_count || 0), (state.socialData.online_players || []).length);

  const elSp = document.getElementById("kpiTotalSpartans");
  const elHr = document.getElementById("kpiTotalHours");
  const elRk = document.getElementById("kpiRankedSpartans");
  const elOn = document.getElementById("kpiOnlineNow");
  if (elSp) elSp.textContent = formatNumber(visible.length);
  if (elHr) elHr.textContent = `${totalHours.toFixed(1)}h`;
  if (elRk) elRk.textContent = formatNumber(rankedCount);
  if (elOn) elOn.textContent = formatNumber(onlineCount);

  const hkSp = document.getElementById("homeKpiSpartans");
  const hkOn = document.getElementById("homeKpiOnline");
  const hkLb = document.getElementById("homeKpiLobbies");
  const hkHr = document.getElementById("homeKpiHours");
  const tbOn = document.getElementById("topbarOnlineCount");
  if (hkSp) hkSp.textContent = formatNumber(visible.length);
  if (hkOn) hkOn.textContent = formatNumber(onlineCount);
  if (hkLb) hkLb.textContent = formatNumber(state.liveLobbies.length);
  if (hkHr) hkHr.textContent = `${totalHours.toFixed(1)}h`;
  if (tbOn) tbOn.textContent = formatNumber(onlineCount);
}

function renderDirectory() {
  if (state.suiteGame === "openforge") state.suiteGame = "all";
  renderSummaryKpis();
  const gtStrip = document.getElementById("gtStrip");
  const customNote = document.getElementById("customSandboxNote");
  const rankedNote = document.getElementById("rankedOptInNote");
  const customFeedCard = document.getElementById("customFeedCard");
  const tableTitle = document.getElementById("tableTitle");
  const tableCountTag = document.getElementById("tableCountTag");
  const thead = document.getElementById("dirThead");
  const tbody = document.getElementById("dirTbody");

  gtStrip?.classList.toggle("hidden", state.mode !== "multiplayer");
  customNote?.classList.toggle("hidden", state.mode !== "custom");
  rankedNote?.classList.toggle("hidden", state.mode !== "ranked");
  customFeedCard?.classList.toggle("hidden", state.mode !== "custom");

  const modeTitles = {
    firefight: "FIREFIGHT COMMUNITY DIRECTORY",
    campaign: "CAMPAIGN VETERANS DIRECTORY",
    multiplayer: "SOCIAL MULTIPLAYER PLAYLISTS",
    custom: "CUSTOM, ZOMBIES & FORGE SANDBOX",
    ranked: "PEER-ATTESTED RANKED STANDINGS (1-100)"
  };
  if (tableTitle) {
    const suitePrefix = {
      all: "", faberce: "FABERCE // ",
      spv3: "HALO SPV3 // ", stubbs: "STUBBS THE ZOMBIE // ", xbox: "ORIGINAL XBOX (DISPLAY-ONLY) // "
    }[state.suiteGame] || "";
    tableTitle.textContent = suitePrefix + (modeTitles[state.mode] || "COMMUNITY DIRECTORY");
  }
  document.getElementById("nonScoringNotice")?.classList.toggle("hidden", state.suiteGame !== "xbox");

  const players = getDisplayPlayers();
  if (tableCountTag) tableCountTag.textContent = `${players.length} SPARTANS • ZERO PUBLIC K/D`;

  let headers = "";
  if (state.mode === "firefight") {
    headers = `<tr><th>#</th><th>Spartan</th><th>MCC Tour</th><th>Sets / Waves</th><th>Matches</th><th>Time Played</th><th>Medals</th><th>FF Score</th></tr>`;
  } else if (state.mode === "campaign") {
    headers = `<tr><th>#</th><th>Spartan</th><th>MCC Tour</th><th>Missions</th><th>Heroic / Leg</th><th>Skulls</th><th>Time Played</th><th>1000G</th><th>Campaign Score</th></tr>`;
  } else if (state.mode === "custom") {
    headers = `<tr><th>#</th><th>Spartan</th><th>Custom Matches</th><th>Modified Rule Matches</th><th>Time Played</th><th>Medals</th><th>Trust</th></tr>`;
  } else if (state.mode === "ranked") {
    headers = `<tr><th>#</th><th>Spartan</th><th>Halo 3 Skill</th><th>Rank Pts</th><th>Ranked Matches</th><th>Wins / Draws</th><th>Time Played</th></tr>`;
  } else {
    const gt = state.mpGametypeFilter;
    if (gt === "ctf") {
      headers = `<tr><th>#</th><th>Spartan</th><th>CTF Matches</th><th>Flag Captures</th><th>Flag Returns</th><th>Assists</th><th>Time</th><th>Score</th></tr>`;
    } else if (gt === "oddball") {
      headers = `<tr><th>#</th><th>Spartan</th><th>Oddball Matches</th><th>Skull Hold Time</th><th>Carrier Kills</th><th>Assists</th><th>Time</th><th>Score</th></tr>`;
    } else if (gt === "koth") {
      headers = `<tr><th>#</th><th>Spartan</th><th>KOTH Matches</th><th>Hill Control Time</th><th>Assists</th><th>Time</th><th>Score</th></tr>`;
    } else if (gt === "race") {
      headers = `<tr><th>#</th><th>Spartan</th><th>Race Matches</th><th>Laps Completed</th><th>Time</th><th>Score</th></tr>`;
    } else if (gt === "slayer") {
      headers = `<tr><th>#</th><th>Spartan</th><th>Slayer Matches</th><th>Assists</th><th>Time</th><th>Score</th></tr>`;
    } else {
      headers = `<tr><th>#</th><th>Spartan</th><th>Social Matches</th><th>Time Played</th><th>Assists</th><th>MP Medals</th><th>Social Score</th></tr>`;
    }
  }
  if (thead) thead.innerHTML = headers;

  if (!players.length) {
    tbody.innerHTML = `<tr><td colspan="9" style="text-align:center;padding:28px;color:var(--text-dim);">No Spartan records match the current filter. Play a match in FaberCE or search for another tag.</td></tr>`;
  } else {
    tbody.innerHTML = players.map((p, idx) => {
      const rankCls = idx === 0 ? "top-1" : idx === 1 ? "top-2" : idx === 2 ? "top-3" : "";
      const tourPal = MCC_TOUR_PALETTES[(Number(p.mcc_tour || 1) - 1) % MCC_TOUR_PALETTES.length];
      const tourBadge = `<div style="display:flex;align-items:center;gap:8px;">${renderMccRankIconSvg(p.mcc_tour, p.mcc_rank_in_tour, 28)}<span class="mcc-tour-chip" style="border-color:${tourPal.border};color:${tourPal.fg};">${escapeHtml(p.mcc_rank_name)}</span></div>`;
      const trustMeta = getTrustBadgeMeta(p.trust_tier);
      let cols = "";

      if (state.mode === "firefight") {
        cols = `
          <td>${tourBadge}</td>
          <td class="val-strong">${formatNumber(p.firefight.sets)} / ${formatNumber(p.firefight.waves)}</td>
          <td class="val-dim">${formatNumber(p.firefight.matches)}</td>
          <td class="val-dim">${formatDuration(p.firefight.seconds || p.total_seconds)}</td>
          <td class="val-gold">${formatNumber(getTotalCampFfMedals(p))}</td>
          <td class="val-gold">${formatNumber(p.firefight.score)}</td>
        `;
      } else if (state.mode === "campaign") {
        cols = `
          <td>${tourBadge}</td>
          <td class="val-strong">${formatNumber(p.campaign.missions)} / 10</td>
          <td class="val-dim">${formatNumber(p.campaign.legendary_clears)}</td>
          <td class="val-dim">${formatNumber(p.campaign.skulls_max)}</td>
          <td class="val-dim">${getCombinedCareerHours(p)}</td>
          <td class="val-gold">${formatNumber(p.achievement_score)}G</td>
          <td class="val-strong">${formatNumber(p.campaign.score)}</td>
        `;
      } else if (state.mode === "custom") {
        cols = `
          <td class="val-strong">${formatNumber(p.custom_social.matches)}</td>
          <td class="val-dim">${formatNumber(p.custom_social.modified_matches)}</td>
          <td class="val-dim">${formatDuration(p.custom_social.play_seconds)}</td>
          <td class="val-gold">${formatNumber(getTotalMedals(p, "custom"))}</td>
          <td><span class="trust-badge ${trustMeta.cls}">${trustMeta.label}</span></td>
        `;
      } else if (state.mode === "ranked") {
        cols = `
          <td><div style="display:flex;align-items:center;gap:8px;">${renderH3RankedIconSvg(p.ranked.rank_index, 30)}<span>${escapeHtml(p.ranked.rank_name)}</span></div></td>
          <td class="val-gold">${formatNumber(p.ranked.points)}</td>
          <td class="val-dim">${formatNumber(p.ranked.matches)}</td>
          <td class="val-strong">${formatNumber(p.ranked.wins)}W / ${formatNumber(p.ranked.draws)}D</td>
          <td class="val-dim">${formatDuration(p.ranked.seconds)}</td>
        `;
      } else {
        const gtKey = state.mpGametypeFilter;
        const g = p.gametypes?.[gtKey] || {};
        if (gtKey === "ctf") {
          cols = `<td class="val-strong">${formatNumber(g.matches)}</td><td class="val-gold">${formatNumber(g.obj_primary)}</td><td class="val-strong">${formatNumber(g.obj_secondary)}</td><td class="val-dim">${formatNumber(g.assists)}</td><td class="val-dim">${formatDuration(g.play_seconds)}</td><td class="val-dim">${formatNumber(g.score)}</td>`;
        } else if (gtKey === "oddball") {
          cols = `<td class="val-strong">${formatNumber(g.matches)}</td><td class="val-gold">${formatClockSeconds(g.obj_primary)}</td><td class="val-strong">${formatNumber(g.obj_secondary)}</td><td class="val-dim">${formatNumber(g.assists)}</td><td class="val-dim">${formatDuration(g.play_seconds)}</td><td class="val-dim">${formatNumber(g.score)}</td>`;
        } else if (gtKey === "koth") {
          cols = `<td class="val-strong">${formatNumber(g.matches)}</td><td class="val-gold">${formatClockSeconds(g.obj_primary)}</td><td class="val-dim">${formatNumber(g.assists)}</td><td class="val-dim">${formatDuration(g.play_seconds)}</td><td class="val-dim">${formatNumber(g.score)}</td>`;
        } else if (gtKey === "race") {
          cols = `<td class="val-strong">${formatNumber(g.matches)}</td><td class="val-gold">${formatNumber(g.obj_primary)}</td><td class="val-dim">${formatDuration(g.play_seconds)}</td><td class="val-dim">${formatNumber(g.score)}</td>`;
        } else if (gtKey === "slayer") {
          cols = `<td class="val-strong">${formatNumber(g.matches)}</td><td class="val-dim">${formatNumber(g.assists)}</td><td class="val-dim">${formatDuration(g.play_seconds)}</td><td class="val-strong">${formatNumber(g.score)}</td>`;
        } else {
          cols = `<td class="val-strong">${formatNumber(p.multiplayer.matches)}</td><td class="val-dim">${formatDuration(p.multiplayer.seconds)}</td><td class="val-dim">${formatNumber(p.multiplayer.assists)}</td><td class="val-gold">${formatNumber(getTotalMpMedals(p))}</td><td class="val-strong">${formatNumber(p.multiplayer.score)}</td>`;
        }
      }

      return `
        <tr data-player-id="${escapeHtml(p.player_id)}">
          <td class="rank-num ${rankCls}">#${idx + 1}</td>
          <td>${buildSpartanCellHtml(p)}</td>
          ${cols}
        </tr>
      `;
    }).join("");
  }

  tbody.querySelectorAll("tr[data-player-id]").forEach((tr) => {
    tr.addEventListener("click", () => {
      const pid = tr.getAttribute("data-player-id");
      const found = state.rawPlayers.find((x) => x.player_id === pid);
      if (found) openServiceRecord(found);
    });
  });

  // Render Recent Custom/Modded Feed when Custom & Fun mode is active
  if (state.mode === "custom") {
    const customRows = [];
    for (const p of players) {
      for (const m of (p.recent_matches || [])) {
        if (m.custom_modified || String(m.mode || "").toLowerCase() === "custom" || (Array.isArray(m.rule_mods) && m.rule_mods.length)) {
          customRows.push({ player: p, m });
        }
      }
    }
    const feedBody = document.getElementById("customFeedBody");
    if (feedBody) {
      feedBody.innerHTML = customRows.length
        ? customRows.slice(0, 20).map(({ player, m }) => `
            <tr data-player-id="${escapeHtml(player.player_id)}">
              <td><strong>${escapeHtml(player.gamertag)}</strong></td>
              <td><span class="gt-tag">${escapeHtml(m.variant_name || m.gametype || "Custom Variant")}</span></td>
              <td class="val-dim">${escapeHtml(m.map || m.map_name || "Custom Map")}</td>
              <td>${(m.rule_mods || ["Modified"]).map((mod) => `<span class="mod-tag">${escapeHtml(mod)}</span>`).join("")}</td>
              <td class="val-dim">${formatClockSeconds(m.duration_seconds || 0)}</td>
              <td class="val-gold">${formatNumber(m.medals || 0)}</td>
            </tr>
          `).join("")
        : `<tr><td colspan="6" style="text-align:center;color:var(--text-muted);padding:18px;">No recent modified or meme-server matches recorded yet.</td></tr>`;
    }
  }
}

function setActiveView(viewName) {
  state.view = viewName;
  const viewIds = {
    home: "viewHome",
    directory: "viewDirectory",
    lobbies: "viewLobbies",
    fileshare: "viewFileshare",
    record: "viewRecord",
    challenges: "viewChallenges",
    locker: "viewLocker",
    events: "viewEvents",
    packs: "viewPacks",
    comms: "viewComms",
    cloud: "viewCloud",
    philosophy: "viewPhilosophy",
    moderation: "viewModeration",
    hub_ce: "viewHubCE",
    hub_h2: "viewHubH2",
    hub_h3: "viewHubH3",
    hub_odst: "viewHubODST",
    hub_reach: "viewHubReach",
    hub_locker: "viewHubLocker"
  };
  Object.entries(viewIds).forEach(([k, id]) => {
    document.getElementById(id)?.classList.toggle("hidden", k !== viewName);
  });
  document.querySelectorAll(".nav-link[data-view]").forEach((btn) => {
    btn.classList.toggle("active", btn.getAttribute("data-view") === viewName || (viewName === "record" && btn.getAttribute("data-view") === "directory"));
  });
  closeMobileRail();

  if (viewName === "home") renderHomeView();
  if (viewName === "directory") renderDirectory();
  if (viewName === "lobbies") { renderFireteamPanel(); renderLobbiesView(); fetchLiveLobbies(); fetchFireteamParty(); }
  if (viewName === "fileshare") { renderFileshareView(); fetchFileshare(); }
  if (viewName === "challenges") renderChallengesView();
  if (viewName === "locker") { renderLockerView(); loadLockerView(); }
  if (viewName === "events") renderEventsView();
  if (viewName === "packs") {
    setWorkshopSub(state.workshopSub || "packs");
    renderPacksView();
    renderThemesView();
  }
  if (viewName === "comms") renderCommsView();
  if (viewName === "cloud") { renderCloudView(); fetchCloudSaves(); fetchLiteManifest(); }
  if (viewName === "moderation" && window.FaberSafety && typeof window.FaberSafety.refreshModQueue === "function") {
    window.FaberSafety.refreshModQueue();
  }
  if (window.FaberMultiGameHubs && typeof window.FaberMultiGameHubs.onViewChange === "function") {
    window.FaberMultiGameHubs.onViewChange(viewName);
  }
}

function openServiceRecord(player, initialTab = "overview") {
  state.activePlayer = player;
  state.srTab = initialTab;
  state.showPrivateCombat = false;
  state.compareOpen = false;
  setActiveView("record");
  renderServiceRecord();
  window.scrollTo({ top: 0, behavior: "smooth" });
}

function getSuiteGamerscore(p) {
  if (!p) return 0;
  const gp = (p.game_profiles && typeof p.game_profiles === "object") ? p.game_profiles : {};
  const scoredIds = ["faberce", "faberh2", "faberh3", "faberodst", "faberhr", "spv3", "stubbs"];
  let sum = 0;
  for (const gid of scoredIds) {
    if (gid === "faberce") {
      sum += Math.max(Number(gp.faberce?.gamerscore || 0), Number(p.achievement_score || 0));
    } else {
      sum += Number(gp[gid]?.gamerscore || 0);
    }
  }
  return Math.max(Number(p.combined_gamerscore || 0), sum);
}

function getSuiteBreakdownText(p) {
  if (!p) return "";
  const gp = (p.game_profiles && typeof p.game_profiles === "object") ? p.game_profiles : {};
  const labels = {
    faberce: "FaberCE",
    faberh2: "H2",
    faberh3: "H3",
    faberodst: "ODST",
    faberhr: "Reach",
    spv3: "SPV3",
    stubbs: "Stubbs"
  };
  const parts = [];
  for (const gid of Object.keys(labels)) {
    const val = gid === "faberce"
      ? Math.max(Number(gp.faberce?.gamerscore || 0), Number(p.achievement_score || 0))
      : Number(gp[gid]?.gamerscore || 0);
    if (val > 0) parts.push(`${labels[gid]} ${formatNumber(val)}G`);
  }
  if (parts.length > 0) return parts.join(" • ");
  return `FaberCE ${formatNumber(p.achievement_score || 0)}G (${p.achievements_unlocked || 0}/${ACHIEVEMENT_DEFINITIONS.length})`;
}

function renderServiceRecord() {
  const p = state.activePlayer;
  if (!p) return;

  const isOwner = isPlayerOwnedBySession(p);
  const viewerTag = document.getElementById("srViewerModeTag");
  if (viewerTag) {
    viewerTag.textContent = isOwner
      ? "OWNER SESSION • PRIVATE CONTROLS & 3-WAY K/D UNLOCKED"
      : "PUBLIC VIEW • K/D & DEATHS HIDDEN BY DESIGN";
    viewerTag.style.borderColor = isOwner ? "rgba(52,211,153,0.5)" : "rgba(64,152,240,0.35)";
    viewerTag.style.color = isOwner ? "var(--emerald)" : "var(--cyan-bright)";
  }

  const np = getNameplateTheme(p.nameplate_id || 0);
  const hero = document.getElementById("srHeroCard");
  if (hero) {
    hero.style.cssText = `${buildNameplateBgStyle(np, false)}border-color:${np.accent};`;
    hero.classList.toggle("np-animated", Boolean(np.animated));
  }

  const badgeStack = document.getElementById("srBadgeStack");
  if (badgeStack) {
    badgeStack.innerHTML = `
      ${renderCustomEmblemSvg(p.emblem_data, 52)}
      ${renderMccRankIconSvg(p.mcc_tour, p.mcc_rank_in_tour, 44)}
      ${renderH3RankedIconSvg(p.ranked.rank_index, 44)}
    `;
  }

  document.getElementById("srName").textContent = p.gamertag;
  const keyBadge = document.getElementById("srKeyVerified");
  if (keyBadge) {
    keyBadge.textContent = p.ed25519_pubkey
      ? `ED25519 • ${p.ed25519_pubkey.slice(0, 18)}...`
      : `LEGACY ID • ${p.player_id}`;
  }
  renderComparePanel();

  const country = COUNTRY_FLAGS[p.country_code_idx || 0] || COUNTRY_FLAGS[0];
  const isElite = Number(p.armor_loadout?.species || 0) === 1;
  const armorText = isElite
    ? `SANGHEILI • ${ELITE_PRESET_NAMES[p.armor_loadout.elite_preset || 0] || "Custom"}`
    : `SPARTAN-II • ${SPARTAN_PRESET_NAMES[p.armor_loadout?.spartan_preset || 0] || "Mk V"}`;
  const visLabel = p.visibility === "private" ? "Private Profile" : p.visibility === "unlisted" ? "Unlisted" : "Public Directory";

  const visorInfo = getVisorStyleInfo(p.armor_loadout);
  const fxInfo = getArmorFxInfo(p.armor_loadout);
  const wskinInfo = getWeaponSkinInfo(p.armor_loadout);
  const askinInfo = getArmorSkinInfo(p.armor_loadout);
  const fxChipHtml = fxInfo.id > 0
    ? `<span class="chip" style="border-color:${fxInfo.hi};box-shadow:0 0 10px ${fxInfo.hi}55"><span style="display:inline-block;width:9px;height:9px;border-radius:50%;margin-right:5px;vertical-align:-1px;background:radial-gradient(circle,${fxInfo.hi},${fxInfo.lo});border:1px solid rgba(255,255,255,0.5)"></span>FX: ${escapeHtml(fxInfo.name)}</span>`
    : "";
  const wskinChipHtml = wskinInfo.id > 0
    ? `<span class="chip" style="border-color:${wskinInfo.hi};box-shadow:0 0 8px ${wskinInfo.hi}44"><span style="display:inline-block;width:9px;height:9px;border-radius:2px;margin-right:5px;vertical-align:-1px;background:linear-gradient(135deg,${wskinInfo.hi},${wskinInfo.lo});border:1px solid rgba(255,255,255,0.45)"></span>Weapon: ${escapeHtml(wskinInfo.name)}</span>`
    : "";
  const askinChipHtml = askinInfo.id > 0
    ? `<span class="chip" style="border-color:${askinInfo.hi};box-shadow:0 0 8px ${askinInfo.hi}44"><span style="display:inline-block;width:9px;height:9px;border-radius:2px;margin-right:5px;vertical-align:-1px;background:linear-gradient(135deg,${askinInfo.hi},${askinInfo.lo});border:1px solid rgba(255,255,255,0.45)"></span>Armor Coat: ${escapeHtml(askinInfo.name)}</span>`
    : "";
  document.getElementById("srChips").innerHTML = `
    <span class="chip">${escapeHtml(country.code)} • ${escapeHtml(country.name)}</span>
    <span class="chip ${isElite ? "elite" : ""}">${escapeHtml(armorText)}</span>
    <span class="chip gold">${escapeHtml(p.friend_code)}</span>
    <span class="chip">${escapeHtml(np.name)}</span>
    <span class="chip" style="border-color:${visorInfo.hi};box-shadow:0 0 8px ${visorInfo.hi}44"><span style="display:inline-block;width:9px;height:9px;border-radius:2px;margin-right:5px;vertical-align:-1px;background:linear-gradient(135deg,${visorInfo.hi},${visorInfo.lo});border:1px solid rgba(255,255,255,0.45)"></span>Visor: ${escapeHtml(visorInfo.name)}</span>
    ${fxChipHtml}
    ${wskinChipHtml}
    ${askinChipHtml}
  `;

  // KPI cards (positive progression)
  const xpPct = Math.min(100, Math.round(((Number(p.career_xp || 0) % 25000) / 25000) * 100));
  const totalMedalsAll = getTotalCampFfMedals(p) + getTotalMpMedals(p);
  const suiteGs = getSuiteGamerscore(p);
  const suiteMaxGs = 5000;
  document.getElementById("srKpiRow").innerHTML = `
    <div class="sr-kpi">
      <div class="sr-kpi-label">MCC Career Tour ${p.mcc_tour}</div>
      <div class="sr-kpi-val">${escapeHtml(p.mcc_rank_name)}</div>
      <div class="sr-kpi-sub">${formatNumber(p.career_xp)} Career XP</div>
      <div class="bar-track"><div class="bar-fill" style="width:${xpPct}%;"></div></div>
    </div>
    <div class="sr-kpi">
      <div class="sr-kpi-label">Total Hours Played</div>
      <div class="sr-kpi-val">${getCombinedCareerHours(p)}</div>
      <div class="sr-kpi-sub">${formatNumber(p.firefight.matches + p.multiplayer.matches + p.ranked.matches + p.custom_social.matches)} total matches completed</div>
    </div>
    <div class="sr-kpi">
      <div class="sr-kpi-label">Career Medals Earned</div>
      <div class="sr-kpi-val" style="color:var(--gold);">${formatNumber(totalMedalsAll)}</div>
      <div class="sr-kpi-sub">${formatNumber(getTotalCampFfMedals(p))} PvE • ${formatNumber(getTotalMpMedals(p))} MP</div>
    </div>
    <div class="sr-kpi">
      <div class="sr-kpi-label">Suite Gamerscore (5,000G)</div>
      <div class="sr-kpi-val" style="color:var(--gold);">${formatNumber(suiteGs)}G</div>
      <div class="sr-kpi-sub">${escapeHtml(getSuiteBreakdownText(p))}</div>
      <div class="bar-track"><div class="bar-fill gold" style="width:${Math.min(100, Math.round((suiteGs / suiteMaxGs) * 100))}%;"></div></div>
    </div>
  `;

  const privTabBtn = document.getElementById("srPrivacyTabBtn");
  privTabBtn?.classList.toggle("hidden", !isOwner);
  document.querySelectorAll(".sr-tab[data-srtab]").forEach((btn) => {
    btn.classList.toggle("active", btn.getAttribute("data-srtab") === state.srTab);
  });

  const body = document.getElementById("srTabBody");
  if (state.srTab === "overview") {
    body.innerHTML = renderSrOverviewTab(p, isOwner);
    bindSrOverviewHandlers(p);
  } else if (state.srTab === "playlists") {
    body.innerHTML = renderSrPlaylistsTab(p);
  } else if (state.srTab === "medals") {
    body.innerHTML = renderSrMedalsTab(p);
    bindSrMedalsHandlers();
  } else if (state.srTab === "pve") {
    body.innerHTML = renderSrPveTab(p);
  } else if (state.srTab === "achievements") {
    body.innerHTML = renderSrAchievementsTab(p);
    bindSrAchHandlers();
  } else if (state.srTab === "privacy" && isOwner) {
    body.innerHTML = renderSrPrivacyTab(p);
    bindSrPrivacyHandlers(p);
  }
}

function renderSrOverviewTab(p, isOwner) {
  const pinnedHtml = (p.pinned_achievements || [0, 1, 2, 3]).slice(0, 4).map((id) => {
    const def = ACHIEVEMENT_DEFINITIONS.find((a) => a.idx === Number(id)) || ACHIEVEMENT_DEFINITIONS[0];
    const unlocked = Boolean(p.achievements?.[def.key]);
    return `
      <div class="sub-card ${unlocked ? "gold-border" : ""}">
        <div style="display:flex;justify-content:space-between;align-items:center;gap:6px;">
          <strong style="font-size:0.9rem;">${escapeHtml(def.title)}</strong>
          <span class="chal-xp-pill">${def.points}G</span>
        </div>
        <div style="font-size:0.76rem;color:var(--text-dim);margin-top:4px;">${unlocked ? "Unlocked Showcase" : escapeHtml(def.desc)}</div>
      </div>
    `;
  }).join("");

  let privateHtml = "";
  if (isOwner) {
    const priv = p.private_combat || {};
    const ffObj = priv.firefight || priv.ff || {};
    const ffK = Number(ffObj.kills || 0);
    const ffD = Number(ffObj.deaths || 0);
    const ffA = Number(ffObj.assists ?? p.firefight.assists ?? 0);
    const socObj = priv.social || {};
    const mpK = Number(socObj.kills || 0);
    const mpD = Number(socObj.deaths || 0);
    const mpA = Number(socObj.assists ?? p.multiplayer.assists ?? 0);
    const rkObj = priv.ranked || {};
    const rkK = Number(rkObj.kills || 0);
    const rkD = Number(rkObj.deaths || 0);
    const rkA = Number(rkObj.assists || 0);

    privateHtml = `
      <div class="private-combat-box">
        <div class="private-head">
          <div>
            <div style="font-family:var(--font-display);font-weight:700;font-size:1.05rem;color:var(--emerald);letter-spacing:0.05em;">
              OWNER-ONLY PRIVATE COMBAT ANALYTICS (HIDDEN FROM PUBLIC)
            </div>
            <div style="font-size:0.8rem;color:var(--text-dim);">
              Public HaloStats.cc profiles hide all K/D ratios and death counts. Because you are authenticated as the profile owner, you can optionally reveal your separated Firefight / Social MP / Ranked MP breakdown below.
            </div>
          </div>
          <button type="button" id="togglePrivateCombatBtn" class="toggle-btn ${state.showPrivateCombat ? "on" : ""}">
            ${state.showPrivateCombat ? "Hide Private 3-Way K/D" : "Show Private 3-Way K/D"}
          </button>
        </div>
        ${state.showPrivateCombat ? `
          <div class="grid-3" style="margin-top:14px;">
            <div class="sub-card">
              <div style="font-family:var(--font-display);font-weight:700;color:var(--cyan-bright);margin-bottom:6px;">FIREFIGHT PvE K/D</div>
              <div class="val-gold" style="font-size:1.55rem;">${computeKdText(ffK, ffD)}</div>
              <div style="font-size:0.78rem;color:var(--text-dim);margin-top:4px;">
                ${formatNumber(ffK)} Kills • ${formatNumber(ffD)} Deaths • ${formatNumber(ffA)} Assists
              </div>
            </div>
            <div class="sub-card emerald-border">
              <div style="font-family:var(--font-display);font-weight:700;color:var(--emerald);margin-bottom:6px;">SOCIAL MP K/D</div>
              <div class="val-gold" style="font-size:1.55rem;">${computeKdText(mpK, mpD)}</div>
              <div style="font-size:0.78rem;color:var(--text-dim);margin-top:4px;">
                ${formatNumber(mpK)} Kills • ${formatNumber(mpD)} Deaths • ${formatNumber(mpA)} Assists
              </div>
            </div>
            <div class="sub-card gold-border">
              <div style="font-family:var(--font-display);font-weight:700;color:var(--gold);margin-bottom:6px;">RANKED MP K/D</div>
              <div class="val-gold" style="font-size:1.55rem;">${computeKdText(rkK, rkD)}</div>
              <div style="font-size:0.78rem;color:var(--text-dim);margin-top:4px;">
                ${formatNumber(rkK)} Kills • ${formatNumber(rkD)} Deaths • ${formatNumber(rkA)} Assists
              </div>
            </div>
          </div>
        ` : ""}
      </div>
    `;
  }

  return `
    <div class="grid-2" style="margin-bottom:16px;">
      <div class="panel">
        <div class="panel-head"><h3>MODE PROGRESSION SUMMARY</h3><span class="panel-tag">ZERO PUBLIC K/D</span></div>
        <div class="panel-body" style="display:grid;grid-template-columns:1fr 1fr;gap:10px;">
          <div class="sub-card">
            <div class="kpi-lbl">Firefight PvE</div>
            <div class="val-strong" style="font-size:1.2rem;">${formatNumber(p.firefight.sets)} Sets • ${formatNumber(p.firefight.waves)} Waves</div>
            <div style="font-size:0.76rem;color:var(--text-dim);">${formatNumber(p.firefight.matches)} matches • ${formatDuration(p.firefight.seconds)}</div>
          </div>
          <div class="sub-card">
            <div class="kpi-lbl">Campaign</div>
            <div class="val-strong" style="font-size:1.2rem;">${formatNumber(p.campaign.missions)} / 10 Missions</div>
            <div style="font-size:0.76rem;color:var(--text-dim);">${formatNumber(p.campaign.legendary_clears)} Heroic/Leg • ${formatNumber(p.campaign.skulls_max)} Skulls</div>
          </div>
          <div class="sub-card emerald-border">
            <div class="kpi-lbl">Social Playlists</div>
            <div class="val-strong" style="font-size:1.2rem;">${formatNumber(p.multiplayer.matches)} Matches</div>
            <div style="font-size:0.76rem;color:var(--text-dim);">${formatNumber(p.multiplayer.assists)} Assists • ${formatDuration(p.multiplayer.seconds)}</div>
          </div>
          <div class="sub-card amber-border">
            <div class="kpi-lbl">Custom &amp; Ranked</div>
            <div class="val-strong" style="font-size:1.2rem;">${formatNumber(p.custom_social.matches)} Custom • ${formatNumber(p.ranked.matches)} Ranked</div>
            <div style="font-size:0.76rem;color:var(--text-dim);">Halo 3 Skill: ${formatNumber(p.ranked.points)} pts (${escapeHtml(p.ranked.rank_name)})</div>
          </div>
        </div>
      </div>

      <div class="panel">
        <div class="panel-head"><h3>PINNED SHOWCASE ACHIEVEMENTS</h3><span class="panel-tag">${p.achievements_unlocked} UNLOCKED</span></div>
        <div class="panel-body" style="display:grid;grid-template-columns:1fr 1fr;gap:10px;">
          ${pinnedHtml}
        </div>
      </div>
    </div>
    <div class="panel" style="margin-top:16px;">
      <div class="panel-head"><h3>PLAYABLE SUITE PROGRESSION</h3><span class="panel-tag">SUITE ${formatNumber(getSuiteGamerscore(p))}G / 5,000G</span></div>
      <div class="panel-body">
        <div class="grid-3">
          ${(() => {
            const ids = ["faberce", "faberh3", "faberodst", "spv3", "stubbs"];
            if (Number(p.game_profiles?.faberh2?.gamerscore || 0) > 0) ids.push("faberh2");
            if (Number(p.game_profiles?.faberhr?.gamerscore || 0) > 0) ids.push("faberhr");
            const titles = {
              faberce: "FaberCE",
              faberh2: "Halo 2",
              faberh3: "Halo 3",
              faberodst: "Halo 3: ODST",
              faberhr: "Halo: Reach",
              spv3: "Halo SPV3",
              stubbs: "Stubbs the Zombie"
            };
            return ids.map((gid) => {
              const gp = (p.game_profiles && p.game_profiles[gid]) || { gamerscore: 0, stats: {}, achievements: {} };
              const gs = gid === "faberce"
                ? Math.max(Number(gp.gamerscore || 0), Number(p.achievement_score || 0))
                : Number(gp.gamerscore || 0);
              const achCount = Object.values(gp.achievements || {}).filter((v) => Number(v || 0) > 0).length;
              let statLine = `${formatNumber(gp.stats?.total_matches || 0)} Matches • ${achCount} Unlocked`;
              if (gid === "faberce") {
                statLine = `${formatNumber(p.career_xp || 0)} Career XP • ${formatNumber(p.firefight.matches + p.multiplayer.matches)} Matches`;
              } else if (gid === "spv3") {
                statLine = `${formatNumber(gp.stats?.missions_completed || 0)} Missions • ${formatNumber(gp.stats?.score || 0)} Score`;
              } else if (gid === "stubbs") {
                statLine = `${formatNumber(gp.stats?.brains_eaten || 0)} Brains • ${formatNumber(gp.stats?.missions_completed || 0)} Levels`;
              } else if (gid === "faberodst") {
                statLine = `${achCount} Achievements • ${formatNumber(gp.stats?.total_matches || 0)} Matches`;
              } else if (gid === "faberh3") {
                statLine = `${achCount} Achievements • ${formatNumber(gp.stats?.total_matches || 0)} Matches`;
              }
              return `
                <div class="sub-card">
                  <div class="kpi-lbl">${titles[gid]}</div>
                  <div class="val-gold" style="font-size:1.35rem;">${formatNumber(gs)}G <span style="font-size:0.75rem;color:var(--text-dim);">/ 1,000G</span></div>
                  <div style="font-size:0.76rem;color:var(--text-dim);margin-top:4px;">${statLine}</div>
                </div>
              `;
            }).join("");
          })()}
        </div>
        <div class="sub-card openforge-studio-card">
          <div>
            <div class="kpi-lbl">OpenForge Studio &mdash; Custom Map Making Only</div>
            <div style="font-size:0.9rem;color:#fff;font-weight:700;margin-top:2px;">
              ${formatNumber(p.game_profiles?.openforge?.stats?.maps_built || 0)} Maps Built &bull; ${formatNumber(p.game_profiles?.openforge?.stats?.ofpacks_published || 0)} .ofpacks Published
            </div>
            <div style="font-size:0.76rem;color:var(--text-dim);margin-top:2px;">No XP, medals, gamerscore, or leaderboard &mdash; author &amp; share assets via SharedForge Workshop.</div>
          </div>
          <span class="panel-tag">CREATOR TOOL</span>
        </div>
        ${(!isOwner && !p.masked && p.player_id) ? `
          <div class="sub-card" style="display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap;margin-top:10px;">
            <span style="font-size:0.78rem;color:var(--text-dim);">Safety controls for <strong>${escapeHtml(p.gamertag)}</strong></span>
            <div style="display:flex;gap:6px;flex-wrap:wrap;">
              <button type="button" class="safety-pill" data-sr-safety="voice" data-pid="${escapeHtml(p.player_id)}" data-name="${escapeHtml(p.gamertag)}">Mute Voice</button>
              <button type="button" class="safety-pill" data-sr-safety="chat" data-pid="${escapeHtml(p.player_id)}" data-name="${escapeHtml(p.gamertag)}">Mute Chat</button>
              <button type="button" class="safety-pill on-block" data-sr-safety="block" data-pid="${escapeHtml(p.player_id)}" data-name="${escapeHtml(p.gamertag)}">Block</button>
              <button type="button" class="safety-pill" data-sr-report="profile" data-pid="${escapeHtml(p.player_id)}" data-name="${escapeHtml(p.gamertag)}">Report</button>
            </div>
          </div>
        ` : ""}
      </div>
    </div>
    ${privateHtml}
  `;
}

function bindSrOverviewHandlers(p) {
  document.getElementById("togglePrivateCombatBtn")?.addEventListener("click", () => {
    state.showPrivateCombat = !state.showPrivateCombat;
    renderServiceRecord();
  });
  document.querySelectorAll("[data-sr-safety]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const mode = btn.getAttribute("data-sr-safety");
      const pid = btn.getAttribute("data-pid");
      const name = btn.getAttribute("data-name");
      if (!window.setFaberSafety) return;
      if (mode === "voice") window.setFaberSafety({ targetId: pid, targetName: name, muteVoice: true, muteChat: false, blocked: false });
      else if (mode === "chat") window.setFaberSafety({ targetId: pid, targetName: name, muteVoice: false, muteChat: true, blocked: false });
      else if (mode === "block") window.setFaberSafety({ targetId: pid, targetName: name, muteVoice: true, muteChat: true, blocked: true });
    });
  });
  document.querySelectorAll("[data-sr-report]").forEach((btn) => {
    btn.addEventListener("click", () => {
      if (window.openFaberReportModal) {
        window.openFaberReportModal({ targetId: btn.getAttribute("data-pid"), targetName: btn.getAttribute("data-name"), surface: "profile", contextRef: "" });
      }
    });
  });
}

function renderSrPlaylistsTab(p) {
  const gts = p.gametypes || {};
  const cards = [
    { key: "slayer", title: "Slayer", primaryLbl: "Matches", primaryVal: formatNumber(gts.slayer?.matches), sub: `${formatNumber(gts.slayer?.assists)} assists • ${formatDuration(gts.slayer?.play_seconds)}` },
    { key: "ctf", title: "Capture the Flag", primaryLbl: "Flag Captures", primaryVal: formatNumber(gts.ctf?.obj_primary), sub: `${formatNumber(gts.ctf?.obj_secondary)} returns • ${formatNumber(gts.ctf?.matches)} matches` },
    { key: "oddball", title: "Oddball", primaryLbl: "Skull Hold Time", primaryVal: formatClockSeconds(gts.oddball?.obj_primary), sub: `${formatNumber(gts.oddball?.obj_secondary)} carrier kills • ${formatNumber(gts.oddball?.matches)} matches` },
    { key: "koth", title: "King of the Hill", primaryLbl: "Hill Control Time", primaryVal: formatClockSeconds(gts.koth?.obj_primary), sub: `${formatNumber(gts.koth?.assists)} assists • ${formatNumber(gts.koth?.matches)} matches` },
    { key: "race", title: "Race", primaryLbl: "Laps Completed", primaryVal: formatNumber(gts.race?.obj_primary), sub: `${formatDuration(gts.race?.play_seconds)} driven • ${formatNumber(gts.race?.matches)} matches` }
  ];

  return `
    <div class="panel" style="margin-bottom:16px;">
      <div class="panel-head"><h3>PER-GAMETYPE OBJECTIVE &amp; TIME BREAKDOWN</h3><span class="panel-tag">STANDARD PLAYLISTS</span></div>
      <div class="panel-body card-grid-4">
        ${cards.map((c) => `
          <div class="sub-card">
            <div style="font-family:var(--font-display);font-weight:700;font-size:1.05rem;color:var(--cyan-bright);">${c.title}</div>
            <div class="kpi-lbl" style="margin-top:6px;">${c.primaryLbl}</div>
            <div class="val-gold" style="font-size:1.45rem;">${c.primaryVal}</div>
            <div style="font-size:0.78rem;color:var(--text-dim);margin-top:4px;">${c.sub}</div>
          </div>
        `).join("")}
      </div>
    </div>

    <div class="grid-2">
      <div class="panel">
        <div class="panel-head"><h3>CUSTOM / MEME-SERVER SANDBOX</h3><span class="panel-tag">QUARANTINED FROM SOCIAL/RANKED</span></div>
        <div class="panel-body">
          <div style="font-size:1.35rem;font-weight:700;" class="val-strong">${formatNumber(p.custom_social.matches)} Custom Matches</div>
          <div style="font-size:0.84rem;color:var(--text-dim);margin-top:6px;">
            ${formatNumber(p.custom_social.modified_matches)} modified ruleset matches • ${formatDuration(p.custom_social.play_seconds)} played • ${formatNumber(p.custom_social.assists)} assists
          </div>
        </div>
      </div>

      <div class="panel">
        <div class="panel-head"><h3>HALO 3 RANKED SKILL PROGRESSION</h3><span class="panel-tag">PEER-ATTESTED</span></div>
        <div class="panel-body" style="display:flex;align-items:center;gap:14px;">
          ${renderH3RankedIconSvg(p.ranked.rank_index, 54)}
          <div>
            <div style="font-family:var(--font-display);font-size:1.3rem;font-weight:700;color:var(--gold);">${escapeHtml(p.ranked.rank_name)}</div>
            <div style="font-size:0.84rem;color:var(--text-dim);">
              ${formatNumber(p.ranked.points)} Rank Points • ${formatNumber(p.ranked.wins)} Wins • ${formatNumber(p.ranked.draws)} Draws • ${formatDuration(p.ranked.seconds)}
            </div>
          </div>
        </div>
      </div>
    </div>
  `;
}

function renderSrMedalsTab(p) {
  const arr = state.medalMode === "multiplayer" ? (p.mp_medals || []) : (p.medals || []);
  const filteredMedals = MEDAL_DEFINITIONS.filter((m) => state.medalCat === "all" || m.cat === state.medalCat);
  const maxWep = Math.max(1, ...(p.weapon_kills || [0]));

  return `
    <div class="panel" style="margin-bottom:16px;">
      <div class="panel-head">
        <h3>MEDAL CABINET (${state.medalMode === "multiplayer" ? "MULTIPLAYER" : "CAMPAIGN & FIREFIGHT"})</h3>
        <div style="display:flex;gap:8px;flex-wrap:wrap;align-items:center;">
          <button class="pill ${state.medalMode === "camp_ff" ? "active" : ""}" data-medalmode="camp_ff" type="button">Campaign / Firefight</button>
          <button class="pill ${state.medalMode === "multiplayer" ? "active" : ""}" data-medalmode="multiplayer" type="button">Multiplayer</button>
          <button class="pill ${state.medalCat === "all" ? "active" : ""}" data-medalcat="all" type="button">All</button>
          <button class="pill ${state.medalCat === "multikill" ? "active" : ""}" data-medalcat="multikill" type="button">Multikills</button>
          <button class="pill ${state.medalCat === "spree" ? "active" : ""}" data-medalcat="spree" type="button">Sprees</button>
          <button class="pill ${state.medalCat === "skill" ? "active" : ""}" data-medalcat="skill" type="button">Skill</button>
        </div>
      </div>
      <div class="medal-cabinet-grid">
        ${filteredMedals.map((m) => {
          const count = Number(arr[m.idx] || 0);
          return `
            <div class="medal-tile ${count > 0 ? "earned" : ""}" title="${escapeHtml(m.name)}">
              <div class="medal-icon">${escapeHtml(m.abbr || m.name.slice(0, 2).toUpperCase())}</div>
              <div class="medal-info">
                <div class="medal-name">${escapeHtml(m.name)}</div>
                <div class="medal-count">${formatNumber(count)}</div>
              </div>
            </div>
          `;
        }).join("")}
      </div>
    </div>

    <div class="panel">
      <div class="panel-head"><h3>ARSENAL WEAPON MASTERY</h3><span class="panel-tag">TIERED PROGRESSION</span></div>
      <div class="weapon-mastery-grid">
        ${WEAPON_MASTERY_NAMES.map((wName, i) => {
          const val = Number(p.weapon_kills?.[i] || 0);
          const pct = Math.min(100, Math.round((val / maxWep) * 100));
          const tier = val >= 1000 ? "PLATINUM" : val >= 500 ? "GOLD" : val >= 150 ? "SILVER" : "BRONZE";
          const tierCls = `tier-${tier.toLowerCase()}`;
          return `
            <div class="weapon-mastery-card">
              <div class="weapon-mastery-head">
                <span>${escapeHtml(wName)}</span>
                <span class="tier-badge ${tierCls}">${tier}</span>
              </div>
              <div style="font-family:var(--font-mono);font-size:0.78rem;color:var(--text-dim);margin-top:4px;">${formatNumber(val)} hits</div>
              <div class="mastery-bar-track"><div class="mastery-bar-fill" style="width:${pct}%;"></div></div>
            </div>
          `;
        }).join("")}
      </div>
    </div>
  `;
}

function bindSrMedalsHandlers() {
  document.querySelectorAll("[data-medalmode]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.medalMode = btn.getAttribute("data-medalmode");
      renderServiceRecord();
    });
  });
  document.querySelectorAll("[data-medalcat]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.medalCat = btn.getAttribute("data-medalcat");
      renderServiceRecord();
    });
  });
}

function renderSrPveTab(p) {
  const ffMaps = (p.map_records || []).filter((m) => String(m.map || "").toLowerCase().startsWith("ff_") || Number(m.best_set || 0) > 0);
  return `
    <div class="grid-2">
      <div class="panel">
        <div class="panel-head"><h3>FIREFIGHT MAP RECORDS</h3><span class="panel-tag">${ffMaps.length} ARENAS</span></div>
        <div class="table-wrap">
          <table class="spartan-table">
            <thead><tr><th>Map</th><th>Best Score</th><th>Best Set</th><th>Best Wave</th></tr></thead>
            <tbody>
              ${ffMaps.length ? ffMaps.map((m) => `
                <tr>
                  <td><strong>${escapeHtml(m.map)}</strong></td>
                  <td class="val-gold">${formatNumber(m.best_score)}</td>
                  <td class="val-strong">Set ${Number(m.best_set || 0)}</td>
                  <td class="val-dim">Round ${Number(m.best_round || 0)} • Wave ${Number(m.best_wave || 0)}</td>
                </tr>
              `).join("") : `<tr><td colspan="4" style="text-align:center;color:var(--text-muted);padding:18px;">No Firefight map records synced yet.</td></tr>`}
            </tbody>
          </table>
        </div>
      </div>

      <div class="panel">
        <div class="panel-head"><h3>CAMPAIGN MISSION CHECKLIST</h3><span class="panel-tag">${p.campaign.missions} / 10</span></div>
        <div class="panel-body" style="display:grid;grid-template-columns:1fr 1fr;gap:8px;">
          ${CAMPAIGN_MISSION_NAMES.map((mName, idx) => {
            const cm = p.camp_missions?.[idx];
            const cleared = Boolean(cm && (cm.cleared || cm.best_score > 0 || idx < p.campaign.missions));
            return `
              <div class="sub-card ${cleared ? "emerald-border" : ""}">
                <div style="font-weight:700;font-size:0.86rem;">${idx + 1}. ${escapeHtml(mName)}</div>
                <div style="font-size:0.74rem;color:${cleared ? "var(--emerald)" : "var(--text-muted)"};">
                  ${cleared ? `Cleared${cm?.best_score ? ` • ${formatNumber(cm.best_score)} pts` : ""}` : "Not Recorded"}
                </div>
              </div>
            `;
          }).join("")}
        </div>
      </div>
    </div>
  `;
}

function renderSrAchievementsTab(p) {
  const list = ACHIEVEMENT_DEFINITIONS.filter((a) => state.achCat === "all" || a.cat === state.achCat);
  return `
    <div class="panel">
      <div class="panel-head">
        <h3>SPARTAN ACHIEVEMENTS (${p.achievements_unlocked} / ${ACHIEVEMENT_DEFINITIONS.length} • ${p.achievement_score}G)</h3>
        <div style="display:flex;gap:6px;flex-wrap:wrap;">
          ${["all", "firefight", "campaign", "multiplayer", "ranked", "arsenal"].map((cat) => `
            <button class="pill ${state.achCat === cat ? "active" : ""}" data-achcat="${cat}" type="button">${cat.toUpperCase()}</button>
          `).join("")}
        </div>
      </div>
      <div class="achievement-grid">
        ${list.map((a) => {
          const unlocked = Boolean(p.achievements?.[a.key]);
          return `
            <div class="ach-card ${unlocked ? "ach-unlocked" : "ach-locked"}">
              <div class="ach-points-badge">${a.points}G</div>
              <div class="ach-info">
                <div class="ach-title-row">
                  <span class="ach-title">${escapeHtml(a.title)}</span>
                  <span class="ach-status-tag">${unlocked ? "UNLOCKED" : "LOCKED"}</span>
                </div>
                <div class="ach-desc">${escapeHtml(a.desc)}</div>
              </div>
            </div>
          `;
        }).join("")}
      </div>
    </div>
  `;
}

function bindSrAchHandlers() {
  document.querySelectorAll("[data-achcat]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.achCat = btn.getAttribute("data-achcat");
      renderServiceRecord();
    });
  });
}

function renderSrPrivacyTab(p) {
  const vis = p.visibility || "public";
  return `
    <div class="grid-2">
      <div class="panel">
        <div class="panel-head"><h3>ED25519 KEY &amp; DIRECTORY VISIBILITY</h3><span class="panel-tag">EPOCH v${Number(p.reset_epoch || 0)}</span></div>
        <div class="panel-body">
          <div class="sub-card emerald-border" style="margin-bottom:14px;">
            <div class="kpi-lbl">Ed25519 Public Profile Key</div>
            <div style="font-family:var(--font-mono);font-size:0.78rem;color:var(--emerald);word-break:break-all;margin-top:4px;">
              ${escapeHtml(p.ed25519_pubkey || "Legacy key pairing (update FaberCE client to publish Ed25519 key)")}
            </div>
          </div>
          <div style="font-size:0.84rem;color:var(--text-dim);margin-bottom:6px;">
            Choose how your profile appears on HaloStats.cc:
          </div>
          <div class="visibility-grid">
            ${[
              { id: "public", title: "Public Directory", desc: "Visible in HaloStats leaderboards and public search (K/D always hidden)." },
              { id: "unlisted", title: "Unlisted Link-Only", desc: "Excluded from public directory tables; visible only via direct lookup." },
              { id: "private", title: "Hidden (Owner Only)", desc: "Completely hidden from public API queries & friend profile inspection." }
            ].map((v) => `
              <button type="button" class="vis-option ${vis === v.id ? "selected" : ""}" data-vis="${v.id}">
                <strong>${v.title}</strong>
                <span>${v.desc}</span>
              </button>
            `).join("")}
          </div>
        </div>
      </div>

      <div class="panel">
        <div class="panel-head"><h3>SCOPED STAT RESET &amp; PROFILE DELETION</h3><span class="panel-tag">MONOTONIC EPOCH GUARD</span></div>
        <div class="panel-body">
          <p style="font-size:0.83rem;color:var(--text-dim);margin-bottom:10px;">
            Aero-inspired fresh start: reset individual modes or your full online record cleanly with an incrementing <code>reset_epoch</code> so stale match telemetry cannot resurrect old totals.
          </p>
          <div class="reset-actions">
            <button type="button" class="btn-ghost" data-resetscope="social">Reset Social Playlists</button>
            <button type="button" class="btn-ghost" data-resetscope="ranked">Reset Ranked</button>
            <button type="button" class="btn-ghost" data-resetscope="firefight">Reset Firefight</button>
            <button type="button" class="btn-ghost" data-resetscope="custom">Reset Custom</button>
            <button type="button" class="btn-danger" data-resetscope="all">Reset Full Career</button>
          </div>
          <div class="sub-card crimson-border" style="margin-top:16px;">
            <strong style="color:#fda4af;">Delete Online HaloStats Record</strong>
            <p style="font-size:0.78rem;color:var(--text-dim);margin:4px 0 10px;">
              Removes your stored D1 telemetry row and match attestations while leaving your offline FaberCE save intact.
            </p>
            <button type="button" class="btn-danger" id="deleteOnlineProfileBtn">Delete Online Profile</button>
          </div>
        </div>
      </div>
    </div>
  `;
}

function bindSrPrivacyHandlers(p) {
  document.querySelectorAll(".vis-option[data-vis]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      const visibility = btn.getAttribute("data-vis");
      try {
        const res = await fetch("/api/stats", {
          method: "POST",
          headers: authHeaders({ "Content-Type": "application/json" }),
          body: JSON.stringify({ action: "set_visibility", player_id: p.player_id, visibility })
        });
        const data = await res.json();
        if (!res.ok || !data.ok) throw new Error(data.error || "Failed to update visibility");
        p.visibility = data.visibility;
        renderServiceRecord();
        showToast(`Directory visibility set to ${data.visibility.toUpperCase()}`);
      } catch (err) {
        showToast(err.message, true);
      }
    });
  });

  document.querySelectorAll("[data-resetscope]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      const scope = btn.getAttribute("data-resetscope");
      if (!confirm(`Reset ${scope.toUpperCase()} stats for ${p.gamertag}? This increments your signed reset_epoch.`)) return;
      try {
        const res = await fetch("/api/stats", {
          method: "POST",
          headers: authHeaders({ "Content-Type": "application/json" }),
          body: JSON.stringify({ action: "reset_stats", player_id: p.player_id, scope })
        });
        const data = await res.json();
        if (!res.ok || !data.ok) throw new Error(data.error || "Stat reset failed");
        const updated = normalizePlayerPayload(data.player);
        upsertRawPlayer(updated);
        state.activePlayer = updated;
        renderServiceRecord();
        showToast(`Reset ${scope.toUpperCase()} stats (epoch v${data.reset_epoch}).`);
      } catch (err) {
        showToast(err.message, true);
      }
    });
  });

  document.getElementById("deleteOnlineProfileBtn")?.addEventListener("click", async () => {
    if (!confirm(`Permanently delete ${p.gamertag}'s online HaloStats.cc record? Local game saves are untouched.`)) return;
    try {
      const res = await fetch("/api/stats", {
        method: "POST",
        headers: authHeaders({ "Content-Type": "application/json" }),
        body: JSON.stringify({ action: "delete_profile", player_id: p.player_id })
      });
      const data = await res.json();
      if (!res.ok || !data.ok) throw new Error(data.error || "Delete failed");
      state.rawPlayers = state.rawPlayers.filter((x) => x.player_id !== p.player_id);
      state.activePlayer = null;
      setActiveView("directory");
      renderDirectory();
      showToast("Online HaloStats profile removed.");
    } catch (err) {
      showToast(err.message, true);
    }
  });
}

function renderChallengesView() {
  const dayId = currentUtcDayId();
  const weekId = currentUtcWeekId();
  const dailyIdx = [0, 1, 2].flatMap((cat) => selectActiveChallengeIndices(cat, 0, dayId));
  const weeklyIdx = [0, 1, 2].flatMap((cat) => selectActiveChallengeIndices(cat, 1, weekId));

  const ownerPlayer = state.activePlayer ||
    state.rawPlayers.find((p) => isPlayerOwnedBySession(p)) ||
    state.rawPlayers[0] ||
    null;
  const chData = ownerPlayer?.challenges || {};

  const renderDeckCard = (poolIdx, slotArr) => {
    const def = CHALLENGE_POOL[poolIdx % CHALLENGE_POOL.length];
    const progress = Array.isArray(slotArr) ? slotArr.find((entry) => Number(entry?.id) === def.id) : null;
    const cur = Number(progress?.progress ?? progress?.cur ?? 0);
    const tgt = Number(progress?.target || def.target || 1);
    const done = Boolean(progress?.done || cur >= tgt);
    const pct = Math.min(100, Math.round((cur / Math.max(1, tgt)) * 100));
    return `
      <div class="challenge-card ${done ? "is-done" : ""}">
        <div class="challenge-card-head">
          <span>${escapeHtml(def.title)}</span>
          <span class="chal-xp-pill">+${formatNumber(def.xp)} XP</span>
        </div>
        <div style="font-size:0.78rem;color:var(--text-dim);">${escapeHtml(def.desc)}</div>
        <div style="display:flex;justify-content:space-between;font-family:var(--font-mono);font-size:0.7rem;color:var(--cyan-bright);">
          <span>${done ? "COMPLETED" : `${formatNumber(cur)} / ${formatNumber(tgt)}`}</span>
          <span>${pct}%</span>
        </div>
        <div class="bar-track" style="margin-top:2px;"><div class="bar-fill ${done ? "gold" : ""}" style="width:${pct}%;"></div></div>
      </div>
    `;
  };

  const dailyList = document.getElementById("dailyDeckList");
  const weeklyList = document.getElementById("weeklyDeckList");
  if (dailyList) dailyList.innerHTML = dailyIdx.map((idx) => renderDeckCard(idx, chData.daily)).join("");
  if (weeklyList) weeklyList.innerHTML = weeklyIdx.map((idx) => renderDeckCard(idx, chData.weekly)).join("");

  const poolGrid = document.getElementById("chalPoolGrid");
  if (poolGrid) {
    const q = state.challengePoolQuery.trim().toLowerCase();
    const catF = state.challengeCatFilter;
    const filtered = CHALLENGE_POOL.filter((c) => {
      if (catF !== "all" && String(c.cat) !== catF) return false;
      if (q && !c.title.toLowerCase().includes(q) && !c.desc.toLowerCase().includes(q)) return false;
      return true;
    });
    poolGrid.innerHTML = filtered.map((c) => `
      <div class="challenge-card">
        <div class="challenge-card-head">
          <span>${escapeHtml(c.title)}</span>
          <span class="chal-xp-pill">+${formatNumber(c.xp)} XP</span>
        </div>
        <div style="font-size:0.76rem;color:var(--text-dim);">${escapeHtml(c.desc)}</div>
        <div style="font-family:var(--font-mono);font-size:0.68rem;color:var(--text-muted);">Goal: ${formatNumber(c.target)}</div>
      </div>
    `).join("");
  }
}

function updateChallengeCountdowns() {
  const now = new Date();
  const nextDay = Date.UTC(now.getUTCFullYear(), now.getUTCMonth(), now.getUTCDate() + 1, 0, 0, 0);
  const secDay = Math.max(0, Math.floor((nextDay - now.getTime()) / 1000));
  const dh = String(Math.floor(secDay / 3600)).padStart(2, "0");
  const dm = String(Math.floor((secDay % 3600) / 60)).padStart(2, "0");
  const ds = String(secDay % 60).padStart(2, "0");
  const dailyEl = document.getElementById("dailyTimerVal");
  if (dailyEl) dailyEl.textContent = `${dh}:${dm}:${ds} UTC`;
  const homeDailyEl = document.getElementById("homeDailyTimer");
  if (homeDailyEl) homeDailyEl.textContent = `${dh}:${dm} UTC`;

  const dayOfWeek = now.getUTCDay();
  const daysToMon = (8 - dayOfWeek) % 7 || 7;
  const nextWeek = Date.UTC(now.getUTCFullYear(), now.getUTCMonth(), now.getUTCDate() + daysToMon, 0, 0, 0);
  const secWeek = Math.max(0, Math.floor((nextWeek - now.getTime()) / 1000));
  const wd = Math.floor(secWeek / 86400);
  const wh = Math.floor((secWeek % 86400) / 3600);
  const weeklyEl = document.getElementById("weeklyTimerVal");
  if (weeklyEl) weeklyEl.textContent = `${wd}d ${wh}h UTC`;
}

function renderEventsView() {
  const grid = document.getElementById("eventsGrid");
  const adminBtn = document.getElementById("openAdminEventsBtn");
  const isAdmin = Boolean(state.currentAccount && state.currentAccount.is_admin);
  adminBtn?.classList.toggle("hidden", !isAdmin);

  const liveCount = state.liveEvents.filter((e) => Boolean(e.currently_active)).length;
  const badge = document.getElementById("eventsNavBadge");
  if (badge) badge.textContent = liveCount > 0 ? `${liveCount} LIVE` : "SCHED";

  if (!grid) return;
  grid.innerHTML = state.liveEvents.length
    ? state.liveEvents.map((ev) => {
        const isLive = Boolean(ev.currently_active);
        const npTheme = getNameplateTheme(ev.nameplate_id ?? 56);
        return `
          <div class="event-card ${isLive ? "is-live" : ""}">
            <div style="display:flex;justify-content:space-between;align-items:center;gap:6px;">
              <span style="font-family:var(--font-display);font-weight:700;font-size:1.1rem;color:${isLive ? "var(--emerald)" : "#fff"};">
                ${escapeHtml(ev.title || ev.event_id)}
              </span>
              <span class="nav-badge ${isLive ? "" : "gold"}">${isLive ? "ACTIVE" : "SCHEDULED"}</span>
            </div>
            <p style="font-size:0.82rem;color:var(--text-dim);">${escapeHtml(ev.description || "")}</p>
            <div class="event-np-preview" style="${buildNameplateBgStyle(npTheme, false)}border:1px solid ${npTheme.border}55;border-left:3px solid ${npTheme.border};">
              <span style="font-family:var(--font-mono);font-size:0.7rem;color:#fff;text-shadow:0 1px 4px #000;">${escapeHtml(npTheme.name || `Nameplate #${ev.nameplate_id ?? 56}`)}</span>
            </div>
            <div style="font-family:var(--font-mono);font-size:0.68rem;color:var(--text-muted);margin-top:auto;">
              UTC Window: ${escapeHtml(ev.start_utc || "01-01")} &ndash; ${escapeHtml(ev.end_utc || "12-31")}
            </div>
          </div>
        `;
      }).join("")
    : `<div class="sub-card">Loading seasonal Halo CE event schedule...</div>`;
}

function formatGameBadge(activeGame) {
  const g = String(activeGame || "").trim().toLowerCase();
  if (!g) return "";
  const isExt = g === "opence" || g === "content_evolved" || g === "chupathingy" || g === "mantlecs" || g === "custom";
  const label = {
    faberonline: "HUB", fabersuite: "HUB", xbox: "XBOX", faberce: "FABERCE", openforge: "OPENFORGE",
    spv3: "SPV3", stubbs: "STUBBS", opence: "OPENCE", content_evolved: "CEVOLVED", chupathingy: "CHUPA",
    mantlecs: "MANTLE CS", custom: "CUSTOM"
  }[g] || g.toUpperCase();
  return `<span class="game-presence-badge ${isExt ? "ext" : ""}">[${label}]</span>`;
}

function renderCommsView() {
  const onlineList = state.socialData.online_players || [];
  const onlineTag = document.getElementById("commsOnlineTag");
  const onlineCount = Math.max(Number(state.socialData.online_count || 0), onlineList.length);
  if (onlineTag) onlineTag.textContent = `${onlineCount} ONLINE IN-GAME`;

  const reqBox = document.getElementById("commsRequests");
  if (reqBox) {
    const reqs = state.socialData.incoming_requests || [];
    reqBox.innerHTML = reqs.map((r) => `
      <div class="sub-card gold-border" style="display:flex;align-items:center;justify-content:space-between;gap:8px;">
        <div><strong>${escapeHtml(r.gamertag || r.player_id)}</strong> sent a friend request</div>
        <div style="display:flex;gap:6px;">
          <button type="button" class="btn-ghost" data-acceptpid="${escapeHtml(r.player_id)}">Accept</button>
          <button type="button" class="btn-danger" data-declinepid="${escapeHtml(r.player_id)}">Decline</button>
        </div>
      </div>
    `).join("");

    reqBox.querySelectorAll("[data-acceptpid]").forEach((b) => {
      b.addEventListener("click", () => handleSocialAction("friend_respond", { from_id: b.getAttribute("data-acceptpid"), accept: true }));
    });
    reqBox.querySelectorAll("[data-declinepid]").forEach((b) => {
      b.addEventListener("click", () => handleSocialAction("friend_respond", { from_id: b.getAttribute("data-declinepid"), accept: false }));
    });
  }

  const friendsBox = document.getElementById("commsFriends");
  if (friendsBox) {
    const friends = state.socialData.friends || [];
    friendsBox.innerHTML = friends.length
      ? friends.map((f) => {
          const fDot = presenceDotClass(f);
          const fAway = fDot === "away";
          return `
          <div class="sub-card" style="display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap;">
            <div>
              <div style="display:flex;align-items:center;gap:6px;">
                <span class="dot-live ${fDot}" title="${fAway ? "Away" : f.online ? "Online" : "Offline"}"></span>
                <strong>${escapeHtml(f.gamertag || f.player_id)}</strong>
                ${formatGameBadge(f.active_game)}
                ${fAway ? `<span class="panel-tag" style="font-size:0.65rem;padding:1px 5px;color:var(--amber);border-color:rgba(245,158,11,0.45);">AWAY</span>` : ""}
              </div>
              <div style="font-size:0.74rem;color:var(--text-dim);">${escapeHtml(f.activity || f.map_name || (fAway ? "Away" : f.online ? "Online" : "Offline"))}</div>
            </div>
            <div style="display:flex;gap:6px;flex-wrap:wrap;">
              <button type="button" class="btn-ghost" data-inspectpid="${escapeHtml(f.player_id)}">Inspect</button>
              <button type="button" class="safety-pill" data-saf-v="${escapeHtml(f.player_id)}" data-saf-name="${escapeHtml(f.gamertag || f.player_id)}">V-Mute</button>
              <button type="button" class="safety-pill" data-saf-c="${escapeHtml(f.player_id)}" data-saf-name="${escapeHtml(f.gamertag || f.player_id)}">C-Mute</button>
              <button type="button" class="safety-pill on-block" data-saf-b="${escapeHtml(f.player_id)}" data-saf-name="${escapeHtml(f.gamertag || f.player_id)}">Block</button>
              <button type="button" class="safety-pill" data-rpt-pid="${escapeHtml(f.player_id)}" data-rpt-name="${escapeHtml(f.gamertag || f.player_id)}" data-rpt-surf="profile">Report</button>
              <button type="button" class="btn-danger" data-removepid="${escapeHtml(f.player_id)}">Remove</button>
            </div>
          </div>
        `;
        }).join("")
      : `<div style="font-size:0.82rem;color:var(--text-muted);">Connect your profile key to see your synced friends roster.</div>`;

    friendsBox.querySelectorAll("[data-inspectpid]").forEach((b) => {
      b.addEventListener("click", () => {
        const p = state.rawPlayers.find((x) => x.player_id === b.getAttribute("data-inspectpid"));
        if (p) openServiceRecord(p);
      });
    });
    friendsBox.querySelectorAll("[data-removepid]").forEach((b) => {
      b.addEventListener("click", () => handleSocialAction("friend_remove", { target_id: b.getAttribute("data-removepid") }));
    });
  }

  const onBox = document.getElementById("commsOnlineList");
  if (onBox) {
    onBox.innerHTML = onlineList.length
      ? onlineList.map((o) => {
          const oDot = presenceDotClass({ ...o, online: true }) || "on";
          const oAway = oDot === "away";
          return `
          <div class="sub-card" style="display:flex;align-items:center;justify-content:space-between;gap:8px;">
            <div>
              <span class="dot-live ${oDot}" title="${oAway ? "Away" : "Online"}"></span>
              <strong>${escapeHtml(o.gamertag || o.player_id)}</strong>
              ${formatGameBadge(o.active_game)}
              ${oAway ? `<span class="panel-tag" style="font-size:0.65rem;padding:1px 5px;margin-left:4px;color:var(--amber);border-color:rgba(245,158,11,0.45);">AWAY</span>` : ""}
              <span style="font-size:0.74rem;color:var(--text-dim);margin-left:6px;">${escapeHtml(o.activity || o.map_name || (oAway ? "Away" : "In Game"))}</span>
            </div>
            <div style="display:flex;gap:5px;align-items:center;flex-wrap:wrap;">
              <button type="button" class="btn-ghost" data-addpid="${escapeHtml(o.player_id)}">+ Friend</button>
              <button type="button" class="safety-pill" data-saf-v="${escapeHtml(o.player_id)}" data-saf-name="${escapeHtml(o.gamertag || o.player_id)}">V-Mute</button>
              <button type="button" class="safety-pill" data-saf-c="${escapeHtml(o.player_id)}" data-saf-name="${escapeHtml(o.gamertag || o.player_id)}">C-Mute</button>
              <button type="button" class="safety-pill on-block" data-saf-b="${escapeHtml(o.player_id)}" data-saf-name="${escapeHtml(o.gamertag || o.player_id)}">Block</button>
              <button type="button" class="safety-pill" data-rpt-pid="${escapeHtml(o.player_id)}" data-rpt-name="${escapeHtml(o.gamertag || o.player_id)}" data-rpt-surf="profile">Report</button>
            </div>
          </div>
        `;
        }).join("")
      : `<div style="font-size:0.82rem;color:var(--text-muted);">No players broadcasting live presence right now.</div>`;

    onBox.querySelectorAll("[data-addpid]").forEach((b) => {
      b.addEventListener("click", () => handleSocialAction("friend_request", { target: b.getAttribute("data-addpid") }));
    });
  }

  const chatBox = document.getElementById("commsChatBox");
  if (chatBox) {
    const msgs = state.socialData.chat_messages || [];
    chatBox.innerHTML = msgs.length
      ? msgs.map((m) => `
          <div class="chat-line" style="display:flex;justify-content:space-between;align-items:flex-start;gap:8px;">
            <div>
              <span style="font-size:0.7rem;color:var(--gold);margin-right:4px;">[#${escapeHtml(m.room || "global")}]</span>
              <strong style="color:var(--cyan-bright);">${escapeHtml(m.sender_name || m.sender_id)}:</strong>
              <span>${escapeHtml(m.body ?? m.message ?? "")}</span>
            </div>
            ${m.sender_id ? `<button type="button" class="safety-pill" data-rpt-pid="${escapeHtml(m.sender_id)}" data-rpt-name="${escapeHtml(m.sender_name || m.sender_id)}" data-rpt-surf="chat" data-rpt-ref="${escapeHtml(m.id || "")}" data-rpt-snip="${escapeHtml(String(m.body ?? m.message ?? "").slice(0, 180))}">Rpt</button>` : ""}
          </div>
        `).join("")
      : `<div style="color:var(--text-muted);font-size:0.82rem;">Global Comms idle. Messages sync directly with FaberCE in-game [F10] Social Drawer.</div>`;
    chatBox.scrollTop = chatBox.scrollHeight;
  }

  document.getElementById("viewComms")?.querySelectorAll("[data-saf-v],[data-saf-c],[data-saf-b],[data-rpt-pid]").forEach((el) => {
    if (el.dataset.safetyBound) return;
    el.dataset.safetyBound = "1";
    el.addEventListener("click", () => {
      if (el.hasAttribute("data-rpt-pid") && window.openFaberReportModal) {
        window.openFaberReportModal({
          targetId: el.getAttribute("data-rpt-pid"),
          targetName: el.getAttribute("data-rpt-name"),
          surface: el.getAttribute("data-rpt-surf") || "chat",
          contextRef: el.getAttribute("data-rpt-ref") || "",
          snippet: el.getAttribute("data-rpt-snip") || ""
        });
      } else if (window.setFaberSafety) {
        const isV = el.hasAttribute("data-saf-v");
        const isC = el.hasAttribute("data-saf-c");
        const isB = el.hasAttribute("data-saf-b");
        const tid = el.getAttribute(isV ? "data-saf-v" : (isC ? "data-saf-c" : "data-saf-b"));
        window.setFaberSafety({
          targetId: tid,
          targetName: el.getAttribute("data-saf-name") || tid,
          muteVoice: isV || isB,
          muteChat: isC || isB,
          blocked: isB
        });
      }
    });
  });
}

function authHeaders(extra = {}) {
  const h = { ...extra };
  if (state.sessionToken) h["Authorization"] = `Bearer ${state.sessionToken}`;
  return h;
}

function getActiveOwnedPlayerId() {
  if (state.currentAccount?.linked_devices?.length) {
    return String(state.currentAccount.linked_devices[0].device_id || "").toUpperCase();
  }
  const owned = state.rawPlayers.find((p) => isPlayerOwnedBySession(p));
  return owned ? owned.player_id : "";
}

async function handleSocialAction(action, payload = {}) {
  const pid = getActiveOwnedPlayerId();
  if (!pid) {
    showToast("Connect your profile key first to use Social Comms.", true);
    openPairModal();
    return;
  }
  try {
    const res = await fetch("/api/social", {
      method: "POST",
      headers: authHeaders({ "Content-Type": "application/json" }),
      body: JSON.stringify({ action, player_id: pid, ...payload })
    });
    const data = await res.json();
    if (!res.ok || !data.ok) throw new Error(data.error || "Social request failed");
    await pollSocialHub();
    renderCommsView();
    showToast("Comms action synced.");
  } catch (err) {
    showToast(err.message, true);
  }
}

async function fetchLiveStats() {
  try {
    const vpid = getActiveOwnedPlayerId();
    const gq = state.suiteGame && state.suiteGame !== "all" ? `&game=${encodeURIComponent(state.suiteGame)}` : "";
    const vq = vpid ? `&viewer_id=${encodeURIComponent(vpid)}` : "";
    const res = await fetch(`/api/stats?t=${Date.now()}${gq}${vq}`, {
      cache: "no-store",
      headers: authHeaders()
    });
    if (!res.ok) return;
    const data = await res.json();
    if (data.presence && typeof data.presence === "object") {
      const mergedPres = { ...state.presenceByPlayer };
      for (const [pid, pv] of Object.entries(data.presence)) {
        if (!pv || typeof pv !== "object") continue;
        const pidUpper = String(pid).toUpperCase();
        const st = String(pv.status || (Number(pv.online || 0) > 0 ? "online" : "offline")).toLowerCase();
        const on = Number(pv.online || 0) > 0 && st !== "offline";
        mergedPres[pidUpper] = { ...pv, player_id: pidUpper, online: on, status: on ? st : "offline" };
      }
      state.presenceByPlayer = mergedPres;
      state.socialData.online_players = Object.values(mergedPres).filter((x) => x && x.online && x.status !== "offline");
    }
    if (Array.isArray(data.players)) {
      state.rawPlayers = data.players.map((p) => normalizePlayerPayload(p)).filter(Boolean);
      if (state.activePlayer) {
        const refreshed = state.rawPlayers.find((x) => x.player_id === state.activePlayer.player_id);
        if (refreshed) state.activePlayer = refreshed;
      }
      if (state.view === "home") renderHomeView();
      else if (state.view === "directory") renderDirectory();
      else if (state.view === "record") renderServiceRecord();
    }
  } catch (_) {}
}

async function pollSocialHub() {
  try {
    const pid = getActiveOwnedPlayerId();
    const roomQ = `&room=${encodeURIComponent(state.commsRoom || "global")}`;
    const qs = pid
      ? `?action=poll&player_id=${encodeURIComponent(pid)}${roomQ}&since=0&t=${Date.now()}`
      : `?action=poll${roomQ}&since=0&t=${Date.now()}`;
    const res = await fetch(`/api/social${qs}`, { cache: "no-store", headers: authHeaders() });
    if (!res.ok) return;
    const data = await res.json();
    const mergedPres = { ...state.presenceByPlayer };
    const apiOnline = Array.isArray(data.online_players)
      ? data.online_players.map((p) => {
          const id = String(p?.player_id || "").toUpperCase();
          const st = String(p?.status || "online").toLowerCase();
          const entry = { ...p, player_id: id, online: true, status: st };
          if (id) mergedPres[id] = { ...(mergedPres[id] || {}), ...entry };
          return entry;
        })
      : null;
    const friendsList = Array.isArray(data.friends)
      ? data.friends.map((f) => {
          const id = String(f?.player_id || "").toUpperCase();
          const st = String(f?.status || (Number(f?.online || 0) > 0 ? "online" : "offline")).toLowerCase();
          const on = Number(f?.online || 0) > 0 && st !== "offline";
          if (id) mergedPres[id] = { ...(mergedPres[id] || {}), ...f, player_id: id, online: on, status: on ? st : "offline" };
          return { ...f, online: on ? 1 : 0, status: on ? st : "offline" };
        })
      : [];
    state.presenceByPlayer = mergedPres;
    const onlineFromPres = Object.values(mergedPres).filter((x) => x && x.online && x.status !== "offline");
    const onlineList = apiOnline !== null ? apiOnline : onlineFromPres;
    state.socialData = {
      friends: friendsList,
      incoming_requests: Array.isArray(data.requests) ? data.requests : [],
      outgoing_requests: [],
      online_players: onlineList,
      online_count: Number(data.online_count ?? onlineList.length ?? 0),
      chat_messages: Array.isArray(data.messages) ? data.messages : [],
      invites: Array.isArray(data.invites) ? data.invites : []
    };
    renderSummaryKpis();
    if (state.view === "home") renderHomeView();
    if (state.view === "directory") renderDirectory();
    if (state.view === "comms") renderCommsView();
    if (state.commsDrawerOpen) renderCommsDrawer();
  } catch (_) {}
}

async function fetchLiveEvents() {
  try {
    const res = await fetch(`/api/events?t=${Date.now()}`, { cache: "no-store" });
    if (!res.ok) return;
    const data = await res.json();
    if (Array.isArray(data.events)) {
      state.liveEvents = data.events;
      renderEventsView();
      if (state.view === "home") renderHomeView();
    }
  } catch (_) {}
}

function formatPackBytes(bytes) {
  const b = Number(bytes || 0);
  if (b >= 1073741824) return `${(b / 1073741824).toFixed(2)} GB`;
  if (b >= 1048576) return `${(b / 1048576).toFixed(1)} MB`;
  if (b >= 1024) return `${Math.round(b / 1024)} KB`;
  return `${b} B`;
}

async function fetchAssetPacks() {
  try {
    const res = await fetch(`/api/packs?t=${Date.now()}`, {
      headers: authHeaders({}),
      cache: "no-store"
    });
    if (!res.ok) return;
    const data = await res.json();
    if (data && data.ok) {
      state.assetPacksData = {
        packs: Array.isArray(data.packs) ? data.packs : [],
        subscribed_ids: Array.isArray(data.subscribed_ids) ? data.subscribed_ids : [],
        my_submissions: Array.isArray(data.my_submissions) ? data.my_submissions : [],
        pending_packs: Array.isArray(data.pending_packs) ? data.pending_packs : [],
        is_admin: Boolean(data.is_admin || (state.currentAccount && state.currentAccount.is_admin))
      };
      renderPacksView();
    }
  } catch (_) {}
}

async function togglePackSubscription(packId, subscribe) {
  if (!state.sessionToken) {
    showToast("Sign in with your FaberOnline account first.", true);
    return;
  }
  try {
    const res = await fetch("/api/packs", {
      method: "POST",
      headers: authHeaders({ "Content-Type": "application/json" }),
      body: JSON.stringify({ action: subscribe ? "subscribe" : "unsubscribe", pack_id: packId })
    });
    const data = await res.json();
    if (!res.ok || !data.ok) throw new Error(data.error || "Subscription update failed");
    await fetchAssetPacks();
    showToast(subscribe ? `Subscribed to ${packId}` : `Unsubscribed from ${packId}`);
  } catch (err) {
    showToast(err.message, true);
  }
}

async function reviewPendingPack(packId, decision) {
  const notes = decision === "rejected"
    ? (window.prompt(`Rejection reason for ${packId}:`, "Invalid release link or digest") || "")
    : "Approved via HaloStats Admin Queue";
  try {
    const res = await fetch("/api/packs", {
      method: "POST",
      headers: authHeaders({ "Content-Type": "application/json" }),
      body: JSON.stringify({ action: "review", pack_id: packId, decision, review_notes: notes })
    });
    const data = await res.json();
    if (!res.ok || !data.ok) throw new Error(data.error || "Review failed");
    await fetchAssetPacks();
    showToast(`Pack ${packId} ${decision}.`);
  } catch (err) {
    showToast(err.message, true);
  }
}

function renderPacksView() {
  const pd = state.assetPacksData || {};
  const packs = pd.packs || [];
  const subSet = new Set(pd.subscribed_ids || []);
  const grid = document.getElementById("packsApprovedGrid");
  const badge = document.getElementById("packsNavBadge");
  if (badge) badge.textContent = packs.length > 0 ? `${packs.length}` : "OFPK";

  if (grid) {
    grid.innerHTML = packs.length
      ? packs.map((p) => {
          const isSub = subSet.has(p.pack_id);
          return `
            <div class="sub-card ${isSub ? "emerald-border" : ""}" style="display:flex;flex-direction:column;gap:8px;">
              <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;">
                <span style="font-family:var(--font-display);font-weight:700;font-size:1.05rem;color:#fff;">${escapeHtml(p.title)}</span>
                <span class="nav-badge ${isSub ? "" : "gold"}">${escapeHtml(String(p.category || "props").toUpperCase())}</span>
              </div>
              <div style="font-family:var(--font-mono);font-size:0.72rem;color:var(--cyan-bright);">
                ${escapeHtml(p.pack_id)} &bull; v${escapeHtml(p.version)} &bull; by ${escapeHtml(p.author_name)}
              </div>
              <p style="font-size:0.82rem;color:var(--text-dim);margin:0;">${escapeHtml(p.description || "SharedForge .ofpack asset library")}</p>
              <div style="font-family:var(--font-mono);font-size:0.72rem;color:var(--text-muted);margin-top:auto;">
                Size: ${formatPackBytes(p.size_bytes)} &bull; Tags: ${Number(p.tag_count || 0)} &bull; Subs: ${Number(p.subscriber_count || 0)}
              </div>
              <div style="display:flex;gap:8px;flex-wrap:wrap;margin-top:4px;">
                <button class="btn-ghost" type="button" data-pack-sub="${escapeHtml(p.pack_id)}" data-pack-sub-val="${isSub ? "false" : "true"}"
                  style="border-color:${isSub ? "#f59e0b" : "var(--emerald)"};color:${isSub ? "#f59e0b" : "var(--emerald)"};">
                  ${isSub ? "Unsubscribe" : "Subscribe"}
                </button>
                <a class="btn-ghost" href="${escapeHtml(p.download_url)}" target="_blank" rel="noopener">Download .ofpack</a>
              </div>
            </div>
          `;
        }).join("")
      : `<div class="sub-card" style="grid-column:1 / -1;">No approved community .ofpack packs yet. Sign in below to submit the first GitHub Release asset pack!</div>`;
  }

  const adminPanel = document.getElementById("packsAdminPanel");
  const pendingList = document.getElementById("packsPendingList");
  const isAdmin = Boolean(pd.is_admin || (state.currentAccount && state.currentAccount.is_admin));
  adminPanel?.classList.toggle("hidden", !isAdmin);
  if (isAdmin && pendingList) {
    const pend = pd.pending_packs || [];
    pendingList.innerHTML = pend.length
      ? pend.map((p) => `
          <div class="sub-card gold-border" style="display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap;">
            <div>
              <div style="font-family:var(--font-display);font-weight:700;color:#fff;">${escapeHtml(p.title)} <span style="font-family:var(--font-mono);font-size:0.75rem;color:var(--gold);">[${escapeHtml(p.pack_id)} v${escapeHtml(p.version)}]</span></div>
              <div style="font-size:0.78rem;color:var(--text-dim);">By ${escapeHtml(p.author_name)} &bull; ${formatPackBytes(p.size_bytes)} &bull; SHA-256: <code>${escapeHtml(p.sha256.slice(0, 16))}...</code></div>
              <div style="font-size:0.76rem;color:var(--cyan-bright);">${escapeHtml(p.download_url)}</div>
            </div>
            <div style="display:flex;gap:8px;">
              <button class="btn-ghost" type="button" data-pack-review="${escapeHtml(p.pack_id)}" data-pack-decision="approved" style="border-color:var(--emerald);color:var(--emerald);">Approve</button>
              <button class="btn-ghost" type="button" data-pack-review="${escapeHtml(p.pack_id)}" data-pack-decision="rejected" style="border-color:#fb7185;color:#fb7185;">Reject</button>
            </div>
          </div>
        `).join("")
      : `<div class="sub-card">No pending asset pack submissions in queue.</div>`;
  }

  const ownBox = document.getElementById("packsOwnSubmissions");
  if (ownBox) {
    const own = pd.my_submissions || [];
    ownBox.innerHTML = own.map((p) => `
      <div class="sub-card" style="display:flex;justify-content:space-between;align-items:center;gap:8px;">
        <div><strong>${escapeHtml(p.title)}</strong> (<code>${escapeHtml(p.pack_id)}</code>) &mdash; Status: <span style="color:var(--gold);">${escapeHtml(p.status.toUpperCase())}</span></div>
        <span style="font-size:0.78rem;color:var(--text-dim);">${escapeHtml(p.review_notes || "Awaiting moderator review")}</span>
      </div>
    `).join("");
  }
}

/* pack & theme actions bound via delegated click handler */

function setWorkshopSub(sub) {
  state.workshopSub = sub === "themes" ? "themes" : "packs";
  document.getElementById("packsSubView")?.classList.toggle("hidden", state.workshopSub !== "packs");
  document.getElementById("themesSubView")?.classList.toggle("hidden", state.workshopSub !== "themes");
  document.querySelectorAll("#packsWorkshopSubbar [data-workshopsub]").forEach((b) => {
    b.classList.toggle("active", b.getAttribute("data-workshopsub") === state.workshopSub);
  });
}

async function fetchOverlayThemes() {
  try {
    const res = await fetch(`/api/themes?t=${Date.now()}`, { headers: authHeaders() });
    const data = await res.json();
    if (res.ok && data.ok) {
      state.overlayThemesData = {
        themes: Array.isArray(data.themes) ? data.themes : [],
        installed_ids: Array.isArray(data.installed_ids) ? data.installed_ids : [],
        my_submissions: Array.isArray(data.my_submissions) ? data.my_submissions : [],
        pending_themes: Array.isArray(data.pending_themes) ? data.pending_themes : [],
        is_admin: Boolean(data.is_admin || (state.currentAccount && state.currentAccount.is_admin))
      };
      renderThemesView();
    }
  } catch (_) {}
}

async function reviewPendingTheme(themeId, decision) {
  const notes = decision === "rejected"
    ? (window.prompt(`Rejection reason for ${themeId}:`, "Invalid release archive or disallowed files") || "")
    : "Approved via HaloStats Admin Queue";
  try {
    const res = await fetch("/api/themes", {
      method: "POST",
      headers: authHeaders({ "Content-Type": "application/json" }),
      body: JSON.stringify({ action: "review", theme_id: themeId, decision, review_notes: notes })
    });
    const data = await res.json();
    if (!res.ok || !data.ok) throw new Error(data.error || "Theme review failed");
    await fetchOverlayThemes();
    showToast(`Theme ${themeId} ${decision}.`);
  } catch (err) {
    showToast(err.message, true);
  }
}

function renderThemesView() {
  const td = state.overlayThemesData || {};
  const kindFilter = state.themesKindFilter || "all";
  const themes = (td.themes || []).filter((t) => kindFilter === "all" || (t.theme_kind || "overlay") === kindFilter);
  const instSet = new Set(td.installed_ids || []);
  const grid = document.getElementById("themesApprovedGrid");
  if (grid) {
    grid.innerHTML = themes.length
      ? themes.map((t) => {
          const isInst = instSet.has(t.theme_id);
          const isFce = (t.theme_kind || "overlay") === "faberce_ui";
          const pri = escapeHtml(t.primary_color || "#5EC8FA");
          const acc = escapeHtml(t.accent_color || "#F5A623");
          const uiMapBadge = isFce && t.ui_map_name
            ? `<span class="nav-badge" style="border-color:var(--emerald);color:var(--emerald);">+ ${escapeHtml(t.ui_map_name)}</span>`
            : "";
          return `
            <div class="sub-card ${isInst ? "emerald-border" : ""}" style="display:flex;flex-direction:column;gap:8px;">
              <div class="theme-mini-preview" style="border:1px solid ${pri}55;background:#0a1524;border-radius:8px;padding:7px 9px;display:flex;flex-direction:column;gap:5px;">
                <div style="display:flex;align-items:center;justify-content:space-between;border-bottom:1px solid ${pri}44;padding-bottom:4px;">
                  <span style="display:inline-flex;align-items:center;gap:5px;font-family:var(--font-mono);font-size:0.62rem;color:${pri};font-weight:700;">
                    <span style="width:7px;height:7px;border-radius:50%;background:${pri};display:inline-block;"></span>${isFce ? "FABERCE UI PACK" : "OVERLAY PREVIEW"}
                  </span>
                  <span style="padding:1px 6px;border-radius:99px;background:${acc}28;border:1px solid ${acc}99;color:${acc};font-family:var(--font-mono);font-size:0.58rem;">${isFce ? "MENU UI" : "[Alt+F1]"}</span>
                </div>
                <div style="display:flex;gap:5px;">
                  <span style="flex:1;height:10px;border-radius:4px;background:${pri}cc;"></span>
                  <span style="flex:1;height:10px;border-radius:4px;background:${acc}cc;"></span>
                  <span style="flex:1;height:10px;border-radius:4px;background:#1e3550;"></span>
                  <span style="flex:1;height:10px;border-radius:4px;background:#0f2035;border:1px solid ${pri}44;"></span>
                </div>
              </div>
              <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap;">
                <span style="font-family:var(--font-display);font-weight:700;font-size:1.05rem;color:#fff;">${escapeHtml(t.title)}</span>
                <span style="display:inline-flex;gap:4px;flex-wrap:wrap;">
                  <span class="nav-badge" style="${isFce ? "border-color:var(--gold);color:var(--gold);" : ""}">${isFce ? "FABERCE UI" : "OVERLAY"}</span>
                  ${uiMapBadge}
                </span>
              </div>
              <div style="font-family:var(--font-mono);font-size:0.72rem;color:var(--cyan-bright);">
                ${escapeHtml(t.theme_id)} &bull; v${escapeHtml(t.version)} &bull; by ${escapeHtml(t.author_name)}
              </div>
              <p style="font-size:0.82rem;color:var(--text-dim);margin:0;">${escapeHtml(t.description || (isFce ? "Custom FaberCE menu & HUD theme pack" : "Custom FaberOnline overlay skin"))}</p>
              <div style="font-family:var(--font-mono);font-size:0.72rem;color:var(--text-muted);margin-top:auto;">
                Size: ${formatPackBytes(t.size_bytes)} &bull; Installs: ${Number(t.install_count || 0)} &bull; SHA: ${escapeHtml(String(t.sha256 || "").slice(0, 12))}...
              </div>
              <div style="display:flex;gap:8px;flex-wrap:wrap;margin-top:4px;">
                <a class="btn-ghost" href="${escapeHtml(t.download_url)}" target="_blank" rel="noopener">Download .zip</a>
                <span style="font-size:0.75rem;color:var(--text-dim);align-self:center;">Install in Hub &rarr; 04 Workshop</span>
              </div>
            </div>
          `;
        }).join("")
      : `<div class="sub-card" style="grid-column:1 / -1;">No approved themes match this filter yet. Sign in below to submit one!</div>`;
  }

  const adminPanel = document.getElementById("themesAdminPanel");
  const pendingList = document.getElementById("themesPendingList");
  const isAdmin = Boolean(td.is_admin || (state.currentAccount && state.currentAccount.is_admin));
  adminPanel?.classList.toggle("hidden", !isAdmin);
  if (isAdmin && pendingList) {
    const pend = td.pending_themes || [];
    pendingList.innerHTML = pend.length
      ? pend.map((t) => `
          <div class="sub-card gold-border" style="display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap;">
            <div>
              <div style="font-family:var(--font-display);font-weight:700;color:#fff;">${escapeHtml(t.title)} <span style="font-family:var(--font-mono);font-size:0.75rem;color:var(--gold);">[${escapeHtml(t.theme_id)} v${escapeHtml(t.version)} &bull; ${escapeHtml((t.theme_kind || "overlay").toUpperCase())}]</span>${t.ui_map_name ? ` <span style="font-size:0.72rem;color:var(--emerald);">+ ${escapeHtml(t.ui_map_name)}</span>` : ""}</div>
              <div style="font-size:0.78rem;color:var(--text-dim);">By ${escapeHtml(t.author_name)} &bull; ${formatPackBytes(t.size_bytes)} &bull; SHA-256: <code>${escapeHtml(String(t.sha256 || "").slice(0, 16))}...</code></div>
              <div style="font-size:0.76rem;color:var(--cyan-bright);">${escapeHtml(t.download_url)}</div>
            </div>
            <div style="display:flex;gap:8px;">
              <button class="btn-ghost" type="button" data-theme-review="${escapeHtml(t.theme_id)}" data-theme-decision="approved" style="border-color:var(--emerald);color:var(--emerald);">Approve</button>
              <button class="btn-ghost" type="button" data-theme-review="${escapeHtml(t.theme_id)}" data-theme-decision="rejected" style="border-color:#fb7185;color:#fb7185;">Reject</button>
            </div>
          </div>
        `).join("")
      : `<div class="sub-card">No pending overlay theme submissions in queue.</div>`;
  }

  const ownBox = document.getElementById("themesOwnSubmissions");
  if (ownBox) {
    const own = td.my_submissions || [];
    ownBox.innerHTML = own.map((t) => `
      <div class="sub-card" style="display:flex;justify-content:space-between;align-items:center;gap:8px;">
        <div><strong>${escapeHtml(t.title)}</strong> (<code>${escapeHtml(t.theme_id)}</code>) &mdash; Status: <span style="color:var(--gold);">${escapeHtml(t.status.toUpperCase())}</span></div>
        <span style="font-size:0.78rem;color:var(--text-dim);">${escapeHtml(t.review_notes || "Awaiting moderator review")}</span>
      </div>
    `).join("");
  }
}

/* theme review action bound via delegated click handler */

function formatAgeSec(epochSec) {
  const diff = Math.max(0, Math.floor(Date.now() / 1000) - Number(epochSec || 0));
  if (diff < 60) return `${diff}s ago`;
  if (diff < 3600) return `${Math.floor(diff / 60)}m ago`;
  if (diff < 86400) return `${Math.floor(diff / 3600)}h ago`;
  return `${Math.floor(diff / 86400)}d ago`;
}

async function fetchLiveLobbies() {
  try {
    const vpid = getActiveOwnedPlayerId();
    const vq = vpid ? `&player_id=${encodeURIComponent(vpid)}` : "";
    const res = await fetch(`/api/lobbies?t=${Date.now()}${vq}`, { cache: "no-store", headers: authHeaders() });
    const data = await res.json();
    if (res.ok && data.ok) {
      state.liveLobbies = Array.isArray(data.lobbies) ? data.lobbies : [];
      state.liveLfg = Array.isArray(data.lfg) ? data.lfg : [];
      const badge = document.getElementById("lobbiesNavBadge");
      if (badge) badge.textContent = state.liveLobbies.length > 0 ? String(state.liveLobbies.length) : "LFG";
      renderSummaryKpis();
      if (state.view === "home") renderHomeView();
      if (state.view === "lobbies") renderLobbiesView();
    }
  } catch (_) {}
}

function renderLobbiesView() {
  const grid = document.getElementById("lobbiesGrid");
  const lfgGrid = document.getElementById("lfgGrid");
  const tag = document.getElementById("lobbiesCountTag");
  if (!grid || !lfgGrid) return;

  const filt = state.lobbyFilter || "all";
  const list = state.liveLobbies.filter((l) => filt === "all" || String(l.edition || "").toLowerCase() === filt);
  if (tag) tag.textContent = `${list.length} ACTIVE LOBB${list.length === 1 ? "Y" : "IES"}`;

  grid.innerHTML = list.length
    ? list.map((l) => `
        <div class="lobby-card">
          <div class="lobby-top">
            <div class="lobby-title">${escapeHtml(l.title || "Untitled Match")}</div>
            <span class="game-presence-badge">${escapeHtml(String(l.edition || "faberce").toUpperCase())}</span>
          </div>
          <div class="lobby-meta">
            <span>Host: <strong>${escapeHtml(l.host_gamertag || "Spartan")}</strong></span>
            <span>&bull; ${escapeHtml(l.map_name || "Blood Gulch")} (${escapeHtml(l.gametype || "CTF")})</span>
          </div>
          <div class="lobby-meta">
            <span>Players: <strong style="color:var(--emerald);">${Number(l.players || 1)}/${Number(l.max_players || 16)}</strong></span>
            <span>&bull; Region: ${escapeHtml(l.region || "Global")}</span>
            ${Array.isArray(l.required_packs) && l.required_packs.length ? `<span>&bull; Packs: ${l.required_packs.length}</span>` : ""}
          </div>
          <div class="lobby-foot">
            <span style="font-size:0.74rem;color:var(--text-muted);">Updated ${formatAgeSec(l.updated_at)}</span>
            <div style="display:flex;gap:6px;align-items:center;">
              ${l.host_player_id ? `<button type="button" class="safety-pill" data-rpt-lobby="${escapeHtml(l.lobby_id || "")}" data-pid="${escapeHtml(l.host_player_id)}" data-name="${escapeHtml(l.host_gamertag || "Spartan")}">Report</button>` : ""}
              ${l.connect_token
                ? `<button type="button" class="btn-ghost" data-copyjoin="${escapeHtml(l.connect_token)}" style="padding:4px 10px;font-size:0.76rem;">Copy Join Address</button>`
                : `<span style="font-size:0.74rem;color:var(--text-muted);">Open in FaberOnline</span>`}
            </div>
          </div>
        </div>
      `).join("")
    : `<div class="sub-card" style="grid-column:1/-1;color:var(--text-dim);">No public lobbies broadcasting right now. Host a game inside <strong>FaberOnline</strong>, <strong>FaberCE</strong>, or <strong>OpenForge</strong> to appear here automatically.</div>`;

  grid.querySelectorAll("[data-copyjoin]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      const addr = btn.getAttribute("data-copyjoin") || "";
      try { await navigator.clipboard.writeText(addr); showToast(`Copied join token: ${addr}`); }
      catch (_) { showToast(addr); }
    });
  });

  const lfgList = state.liveLfg.filter((b) => filt === "all" || String(b.edition || "").toLowerCase() === filt);
  lfgGrid.innerHTML = lfgList.length
    ? lfgList.map((b) => `
        <div class="lfg-card">
          <div class="lobby-top">
            <strong style="color:#fff;">${escapeHtml(b.gamertag || "Spartan")}</strong>
            <span class="game-presence-badge">${escapeHtml(String(b.edition || "faberce").toUpperCase())}</span>
          </div>
          <div style="font-size:0.84rem;color:var(--text-dim);">${escapeHtml(b.message || "Looking for players")}</div>
          <div style="display:flex;justify-content:space-between;align-items:center;gap:6px;">
            <div style="font-size:0.74rem;color:var(--gold);">Needs ${Number(b.slots_needed || 1)} slot(s) &bull; ${formatAgeSec(b.created_at)}</div>
            ${b.player_id ? `<button type="button" class="safety-pill" data-rpt-lfg="${escapeHtml(b.beacon_id || "")}" data-pid="${escapeHtml(b.player_id)}" data-name="${escapeHtml(b.gamertag || "Spartan")}" data-snip="${escapeHtml(String(b.message || "").slice(0, 180))}">Report</button>` : ""}
          </div>
        </div>
      `).join("")
    : `<div class="sub-card" style="grid-column:1/-1;color:var(--text-muted);">No LFG beacons active. Post an LFG beacon from FaberOnline&rsquo;s Social Hub.</div>`;

  grid.querySelectorAll("[data-rpt-lobby]").forEach((btn) => {
    btn.addEventListener("click", () => {
      if (window.openFaberReportModal) {
        window.openFaberReportModal({
          targetId: btn.getAttribute("data-pid"),
          targetName: btn.getAttribute("data-name"),
          surface: "lobby",
          contextRef: btn.getAttribute("data-rpt-lobby") || ""
        });
      }
    });
  });
  lfgGrid.querySelectorAll("[data-rpt-lfg]").forEach((btn) => {
    btn.addEventListener("click", () => {
      if (window.openFaberReportModal) {
        window.openFaberReportModal({
          targetId: btn.getAttribute("data-pid"),
          targetName: btn.getAttribute("data-name"),
          surface: "lfg",
          contextRef: btn.getAttribute("data-rpt-lfg") || "",
          snippet: btn.getAttribute("data-snip") || ""
        });
      }
    });
  });
}

async function fetchFileshare() {
  try {
    const res = await fetch(`/api/fileshare?t=${Date.now()}`, { cache: "no-store" });
    const data = await res.json();
    if (res.ok && data.ok) {
      state.fileshareItems = Array.isArray(data.items) ? data.items : [];
      if (state.view === "home") renderHomeView();
      if (state.view === "fileshare") renderFileshareView();
    }
  } catch (_) {}
}

function renderFileshareView() {
  const grid = document.getElementById("fileshareGrid");
  const tag = document.getElementById("fileshareCountTag");
  if (!grid) return;

  const filt = state.fileshareFilter || "all";
  const list = state.fileshareItems.filter((it) => filt === "all" || String(it.edition || "").toLowerCase() === filt);
  if (tag) tag.textContent = `${list.length} CAPTURE${list.length === 1 ? "" : "S"}`;

  grid.innerHTML = list.length
    ? list.map((it) => {
        const b64 = String(it.image_b64 || "").trim();
        const isSafeB64 = b64.length > 0 && b64.length % 4 === 0 &&
          /^[A-Za-z0-9+/]+={0,2}$/.test(b64) &&
          (b64.startsWith("iVBORw0K") || b64.startsWith("/9j/"));
        const mime = b64.startsWith("/9j/") ? "image/jpeg" : "image/png";
        const src = isSafeB64 ? `data:${mime};base64,${b64}` : "";
        return `
          <div class="fs-card">
            ${src ? `<img class="fs-thumb" src="${src}" alt="${escapeHtml(it.title || "Capture")}" loading="lazy" />` : `<div class="fs-thumb"></div>`}
            <div class="fs-body">
              <div class="lobby-top">
                <div class="fs-title">${escapeHtml(it.title || "F10 Capture")}</div>
                <span class="game-presence-badge">${escapeHtml(String(it.edition || "faberce").toUpperCase())}</span>
              </div>
              <div class="lobby-meta">
                <span>By <strong>${escapeHtml(it.gamertag || "Spartan")}</strong></span>
                <span>&bull; ${formatAgeSec(it.created_at)}</span>
                <span style="margin-left:auto;color:var(--gold);">&hearts; ${Number(it.likes || 0)}</span>
              </div>
            </div>
          </div>
        `;
      }).join("")
    : `<div class="sub-card" style="grid-column:1/-1;color:var(--text-dim);">No shared F10 captures uploaded yet. Press <strong>F10</strong> in-game and share captures from FaberOnline&rsquo;s Locker / File Share drawer.</div>`;
}

function updateHeaderAuthUi() {
  const connectBtn = document.getElementById("connectBtn");
  const pillBtn = document.getElementById("profilePillBtn");
  const pillName = document.getElementById("profilePillName");
  const pillSub = document.getElementById("profilePillSub");
  const pillEmb = document.getElementById("profilePillEmblem");
  const unauthPanel = document.getElementById("authUnauthPanel");
  const connPanel = document.getElementById("connectedAccountPanel");

  const navModBtn = document.getElementById("navAdminModBtn");
  const isAdminAcc = Boolean(state.currentAccount && state.sessionToken && state.currentAccount.is_admin);
  navModBtn?.classList.toggle("hidden", !isAdminAcc);

  if (state.currentAccount && state.sessionToken) {
    connectBtn?.classList.add("hidden");
    pillBtn?.classList.remove("hidden");
    unauthPanel?.classList.add("hidden");
    connPanel?.classList.remove("hidden");

    const pid = getActiveOwnedPlayerId();
    const owned = state.rawPlayers.find((p) => p.player_id === pid);
    if (pillName) pillName.textContent = owned?.gamertag || state.currentAccount.profile_name || state.currentAccount.username;
    if (pillSub) pillSub.textContent = owned?.ed25519_pubkey ? "ED25519 VERIFIED" : "SESSION ACTIVE";
    if (pillEmb) pillEmb.innerHTML = renderCustomEmblemSvg(owned?.emblem_data || { fg: 0, bg: 1, toggle: 1, c1: 6, c2: 0, c3: 3 }, 26);

    const accName = document.getElementById("connectedAccountName");
    const accKey = document.getElementById("connectedAccountKey");
    if (accName) accName.textContent = `${state.currentAccount.profile_name || state.currentAccount.username} (${state.currentAccount.username})`;
    if (accKey) accKey.textContent = owned?.ed25519_pubkey || "Account session active — Ed25519 key synced automatically when FaberCE sends stats.";

    const devsEl = document.getElementById("connectedDevicesList");
    if (devsEl) {
      const devs = state.currentAccount.linked_devices || [];
      devsEl.innerHTML = devs.length
        ? devs.map((d) => `
            <div class="sub-card" style="display:flex;justify-content:space-between;align-items:center;gap:8px;">
              <div>
                <strong>${escapeHtml(d.device_id)}</strong>
                <div style="font-size:0.74rem;color:var(--text-dim);">${escapeHtml(d.device_label || "FaberCE PC")}</div>
              </div>
              <button type="button" class="btn-danger" data-unlinkdev="${escapeHtml(d.device_id)}">Unlink</button>
            </div>
          `).join("")
        : `<div style="font-size:0.8rem;color:var(--text-muted);">No devices linked yet.</div>`;

      devsEl.querySelectorAll("[data-unlinkdev]").forEach((btn) => {
        btn.addEventListener("click", async () => {
          const devId = btn.getAttribute("data-unlinkdev");
          const res = await fetch("/api/stats", {
            method: "POST",
            headers: authHeaders({ "Content-Type": "application/json" }),
            body: JSON.stringify({ action: "unlink_device", device_id: devId })
          });
          const data = await res.json();
          if (res.ok && data.ok) {
            state.currentAccount = data.account;
            saveLocalPersistence();
            updateHeaderAuthUi();
            await fetchLiveStats();
            showToast(`Unlinked ${devId}`);
          }
        });
      });
    }
  } else {
    connectBtn?.classList.remove("hidden");
    pillBtn?.classList.add("hidden");
    unauthPanel?.classList.remove("hidden");
    connPanel?.classList.add("hidden");
  }
  const crChip = document.getElementById("topbarCreditsChip");
  if (crChip) {
    const showCr = Boolean(state.currentAccount && state.sessionToken);
    crChip.classList.toggle("hidden", !showCr);
    if (showCr) crChip.textContent = `${formatNumber(state.locker?.wallet?.credits_balance || 0)} cR`;
  }
  if (state.view === "home") renderHomeView();
  if (state.view === "cloud") renderCloudView();
  if (state.commsDrawerOpen) renderCommsDrawer();
}

function openPairModal() {
  updateHeaderAuthUi();
  document.getElementById("pairModal")?.classList.remove("hidden");
}

function closePairModal() {
  document.getElementById("pairModal")?.classList.add("hidden");
}

function bindEvents() {
  document.getElementById("brandLink")?.addEventListener("click", (e) => {
    e.preventDefault();
    setActiveView("home");
  });

  document.getElementById("mobileRailToggle")?.addEventListener("click", () => {
    document.getElementById("sidebarRail")?.classList.toggle("open");
    document.getElementById("sidebarBackdrop")?.classList.toggle("hidden");
  });
  document.getElementById("sidebarBackdrop")?.addEventListener("click", closeMobileRail);

  document.querySelectorAll("[data-jump-view]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const target = btn.getAttribute("data-jump-view");
      if (target) setActiveView(target);
    });
  });

  document.getElementById("topbarCreditsChip")?.addEventListener("click", () => setActiveView("locker"));
  document.getElementById("toggleCommsDrawerBtn")?.addEventListener("click", () => toggleCommsDrawer());
  document.getElementById("closeCommsDrawerBtn")?.addEventListener("click", () => toggleCommsDrawer(false));
  document.getElementById("drawerChatRoomSelect")?.addEventListener("change", (e) => {
    state.commsRoom = e.target.value || "global";
    const mainSel = document.getElementById("commsChatChannel");
    if (mainSel) mainSel.value = state.commsRoom;
    pollSocialHub();
  });
  document.getElementById("drawerChatForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const inp = document.getElementById("drawerChatInput");
    const msg = inp ? inp.value.trim() : "";
    if (!msg) return;
    const chRoom = document.getElementById("drawerChatRoomSelect")?.value || state.commsRoom || "global";
    const owned = state.rawPlayers.find((p) => isPlayerOwnedBySession(p));
    await handleSocialAction("chat_send", {
      channel: chRoom === "global" ? 0 : 5,
      room: chRoom,
      country_idx: Number(owned?.country_code_idx || 0),
      body: msg
    });
    if (inp) inp.value = "";
    renderCommsDrawer();
  });

  document.getElementById("openCmdPaletteBtn")?.addEventListener("click", openCmdPalette);
  document.getElementById("closeCmdPaletteBtn")?.addEventListener("click", closeCmdPalette);
  document.getElementById("cmdPaletteBackdrop")?.addEventListener("click", (e) => {
    if (e.target === e.currentTarget) closeCmdPalette();
  });
  document.getElementById("cmdPaletteInput")?.addEventListener("input", (e) => {
    state.cmdQuery = e.target.value || "";
    state.cmdSelectedIdx = 0;
    renderCmdPaletteResults();
  });
  document.getElementById("cmdPaletteInput")?.addEventListener("keydown", (e) => {
    const items = getCmdPaletteItems(state.cmdQuery);
    if (e.key === "ArrowDown") {
      e.preventDefault();
      state.cmdSelectedIdx = items.length ? (state.cmdSelectedIdx + 1) % items.length : 0;
      renderCmdPaletteResults();
    } else if (e.key === "ArrowUp") {
      e.preventDefault();
      state.cmdSelectedIdx = items.length ? (state.cmdSelectedIdx - 1 + items.length) % items.length : 0;
      renderCmdPaletteResults();
    } else if (e.key === "Enter" && items[state.cmdSelectedIdx]) {
      e.preventDefault();
      activateCmdItem(items[state.cmdSelectedIdx]);
    }
  });

  document.getElementById("srCompareBtn")?.addEventListener("click", () => {
    state.compareOpen = !state.compareOpen;
    renderComparePanel();
  });
  document.getElementById("srCompareSelect")?.addEventListener("change", (e) => {
    state.compareTargetId = e.target.value || "";
    renderComparePanel();
  });

  document.getElementById("refreshPartyBtn")?.addEventListener("click", fetchFireteamParty);
  document.getElementById("refreshCloudSavesBtn")?.addEventListener("click", fetchCloudSaves);
  document.getElementById("cloudOpenLinkModalBtn")?.addEventListener("click", openPairModal);

  document.querySelectorAll(".nav-link[data-view]").forEach((btn) => {
    btn.addEventListener("click", () => {
      setActiveView(btn.getAttribute("data-view"));
      if (state.view === "directory") renderDirectory();
    });
  });

  document.getElementById("learnPhilosophyBtn")?.addEventListener("click", () => setActiveView("philosophy"));
  document.getElementById("backToDirBtn")?.addEventListener("click", () => {
    setActiveView("directory");
    renderDirectory();
  });

  document.querySelectorAll("#lobbiesFilterBar [data-lobbyed]").forEach((btn) => {
    btn.addEventListener("click", () => {
      document.querySelectorAll("#lobbiesFilterBar [data-lobbyed]").forEach((b) => b.classList.remove("active"));
      btn.classList.add("active");
      state.lobbyFilter = btn.getAttribute("data-lobbyed") || "all";
      renderLobbiesView();
    });
  });
  document.getElementById("refreshLobbiesBtn")?.addEventListener("click", fetchLiveLobbies);

  document.querySelectorAll("#fileshareFilterBar [data-fsed]").forEach((btn) => {
    btn.addEventListener("click", () => {
      document.querySelectorAll("#fileshareFilterBar [data-fsed]").forEach((b) => b.classList.remove("active"));
      btn.classList.add("active");
      state.fileshareFilter = btn.getAttribute("data-fsed") || "all";
      renderFileshareView();
    });
  });
  document.getElementById("refreshFileshareBtn")?.addEventListener("click", fetchFileshare);

  document.getElementById("playerSearchForm")?.addEventListener("submit", (e) => {
    e.preventDefault();
    setActiveView("directory");
    renderDirectory();
  });
  document.getElementById("playerSearchInput")?.addEventListener("input", () => {
    if (state.view === "directory") renderDirectory();
  });

  document.querySelectorAll(".mode-btn[data-mode]").forEach((btn) => {
    btn.addEventListener("click", () => {
      document.querySelectorAll(".mode-btn[data-mode]").forEach((b) => b.classList.remove("active"));
      btn.classList.add("active");
      state.mode = btn.getAttribute("data-mode");
      renderDirectory();
    });
  });

  document.querySelectorAll("#gtStrip .pill[data-gt]").forEach((btn) => {
    btn.addEventListener("click", () => {
      document.querySelectorAll("#gtStrip .pill[data-gt]").forEach((b) => b.classList.remove("active"));
      btn.classList.add("active");
      state.mpGametypeFilter = btn.getAttribute("data-gt");
      renderDirectory();
    });
  });

  document.getElementById("mapFilter")?.addEventListener("change", (e) => {
    state.mapFilter = e.target.value;
    renderDirectory();
  });
  document.getElementById("sortSelect")?.addEventListener("change", (e) => {
    state.sortMetric = e.target.value;
    renderDirectory();
  });
  document.getElementById("showFlaggedToggle")?.addEventListener("change", (e) => {
    state.showFlagged = e.target.checked;
    renderDirectory();
  });

  document.querySelectorAll(".sr-tab[data-srtab]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.srTab = btn.getAttribute("data-srtab");
      renderServiceRecord();
    });
  });

  document.getElementById("srFriendBtn")?.addEventListener("click", () => {
    if (state.activePlayer) handleSocialAction("friend_request", { target: state.activePlayer.player_id });
  });
  document.getElementById("srMessageBtn")?.addEventListener("click", () => {
    setActiveView("comms");
  });
  document.getElementById("srCopyKeyBtn")?.addEventListener("click", async () => {
    if (!state.activePlayer) return;
    const text = state.activePlayer.ed25519_pubkey || state.activePlayer.player_id;
    try { await navigator.clipboard.writeText(text); } catch (_) {}
    showToast(`Copied: ${text.slice(0, 32)}...`);
  });

  // Challenge Pool Filters
  document.querySelectorAll("#chalPoolCats .pill[data-chalcat]").forEach((btn) => {
    btn.addEventListener("click", () => {
      document.querySelectorAll("#chalPoolCats .pill[data-chalcat]").forEach((b) => b.classList.remove("active"));
      btn.classList.add("active");
      state.challengeCatFilter = btn.getAttribute("data-chalcat");
      renderChallengesView();
    });
  });
  document.getElementById("chalPoolSearch")?.addEventListener("input", (e) => {
    state.challengePoolQuery = e.target.value;
    renderChallengesView();
  });

  // Suite Game Switcher Bar & Multi-Room Comms Handlers
  document.querySelectorAll(".game-pill[data-suitegame]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.suiteGame = btn.getAttribute("data-suitegame") || "all";
      document.querySelectorAll(".game-pill[data-suitegame]").forEach((b) =>
        b.classList.toggle("active", b.getAttribute("data-suitegame") === state.suiteGame)
      );
      fetchLiveStats();
      renderDirectory();
    });
  });

  const setCommsRoom = (room) => {
    state.commsRoom = room || "global";
    const sel = document.getElementById("commsChatChannel");
    if (sel) sel.value = state.commsRoom;
    document.querySelectorAll("#commsRoomPills .pill[data-room]").forEach((b) =>
      b.classList.toggle("active", b.getAttribute("data-room") === state.commsRoom)
    );
    pollSocialHub();
  };
  document.querySelectorAll("#commsRoomPills .pill[data-room]").forEach((btn) => {
    btn.addEventListener("click", () => setCommsRoom(btn.getAttribute("data-room") || "global"));
  });
  document.getElementById("commsChatChannel")?.addEventListener("change", (e) => {
    setCommsRoom(e.target.value || "global");
  });

  // Comms Handlers
  document.getElementById("addFriendForm")?.addEventListener("submit", (e) => {
    e.preventDefault();
    const target = document.getElementById("addFriendInput")?.value.trim();
    if (!target) return;
    handleSocialAction("friend_request", { target });
    document.getElementById("addFriendInput").value = "";
  });
  document.getElementById("commsChatForm")?.addEventListener("submit", (e) => {
    e.preventDefault();
    const msg = document.getElementById("commsChatInput")?.value.trim();
    if (!msg) return;
    const chRoom = document.getElementById("commsChatChannel")?.value || state.commsRoom || "global";
    const pid = getActiveOwnedPlayerId();
    const owned = state.rawPlayers.find((p) => p.player_id === pid);
    handleSocialAction("chat_send", {
      gamertag: owned?.gamertag || state.currentAccount?.profile_name || "Spartan",
      channel: chRoom === "global" ? 0 : 5,
      room: chRoom,
      country_idx: Number(owned?.country_code_idx || 0),
      body: msg
    });
    document.getElementById("commsChatInput").value = "";
  });

  // Auth Modal Handlers
  document.getElementById("connectBtn")?.addEventListener("click", openPairModal);
  document.getElementById("profilePillBtn")?.addEventListener("click", () => {
    const owned = state.rawPlayers.find((p) => isPlayerOwnedBySession(p));
    if (owned) openServiceRecord(owned);
    else openPairModal();
  });
  document.getElementById("closePairBtn")?.addEventListener("click", closePairModal);
  document.getElementById("openMyPrivacyBtn")?.addEventListener("click", () => {
    closePairModal();
    const owned = state.rawPlayers.find((p) => isPlayerOwnedBySession(p));
    if (owned) openServiceRecord(owned, "privacy");
  });
  document.getElementById("signOutBtn")?.addEventListener("click", () => {
    const tok = state.sessionToken;
    if (tok) {
      fetch("/api/stats", {
        method: "POST",
        headers: authHeaders({ "Content-Type": "application/json" }),
        body: JSON.stringify({ action: "logout" })
      }).catch(() => {});
    }
    state.currentAccount = null;
    state.sessionToken = "";
    state.locker.loaded = false;
    state.locker.equipped = null;
    saveLocalPersistence();
    updateHeaderAuthUi();
    fetchLiveStats();
    if (state.view === "locker") loadLockerView();
    closePairModal();
    showToast("Signed out of HaloStats.cc.");
  });

  document.querySelectorAll(".auth-tab-btn[data-authtab]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const target = btn.getAttribute("data-authtab");
      document.querySelectorAll(".auth-tab-btn[data-authtab]").forEach((b) => b.classList.remove("active"));
      btn.classList.add("active");
      document.getElementById("authTabPair")?.classList.toggle("hidden", target !== "pair");
      document.getElementById("authTabEd25519")?.classList.toggle("hidden", target !== "ed25519");
      document.getElementById("authTabLegacy")?.classList.toggle("hidden", target !== "legacy");
    });
  });

  document.getElementById("pairForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const code = document.getElementById("pairCodeInput")?.value.trim();
    const statusBox = document.getElementById("pairStatusBox");
    try {
      const action = state.sessionToken ? "link_device" : "login_with_code";
      const res = await fetch("/api/stats", {
        method: "POST",
        headers: authHeaders({ "Content-Type": "application/json" }),
        body: JSON.stringify({ action, code })
      });
      const data = await res.json();
      if (!res.ok || !data.ok) throw new Error(data.error || "Code link failed");
      if (data.token) state.sessionToken = data.token;
      if (data.account) state.currentAccount = data.account;
      saveLocalPersistence();
      updateHeaderAuthUi();
      await fetchLiveStats();
      if (state.view === "locker") loadLockerView();
      closePairModal();
      showToast(`Paired profile ${data.device_id}!`);
    } catch (err) {
      if (statusBox) { statusBox.textContent = err.message; statusBox.style.color = "#fb7185"; }
    }
  });

  document.getElementById("edChallengeForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const pubkey = document.getElementById("edPubKeyInput")?.value.trim();
    const st = document.getElementById("edAuthStatus");
    try {
      const res = await fetch("/api/stats", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ action: "ed25519_challenge", pubkey })
      });
      const data = await res.json();
      if (!res.ok || !data.ok) throw new Error(data.error || "Challenge failed");
      state.pendingChallenge = { nonce: data.nonce, challenge: data.challenge, pubkey };
      document.getElementById("edNonceBox").value = data.challenge;
      document.getElementById("edSignForm")?.classList.remove("hidden");
      if (st) { st.textContent = "Challenge ready. Sign the challenge string with your profile Ed25519 key."; st.style.color = "#34d399"; }
    } catch (err) {
      if (st) { st.textContent = err.message; st.style.color = "#fb7185"; }
    }
  });

  document.getElementById("edSignForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const st = document.getElementById("edAuthStatus");
    const sig = document.getElementById("edSigInput")?.value.trim();
    const pub = document.getElementById("edPubKeyInput")?.value.trim() || state.pendingChallenge?.pubkey;
    if (!state.pendingChallenge) return;
    try {
      const res = await fetch("/api/stats", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({
          action: "ed25519_login",
          nonce: state.pendingChallenge.nonce,
          pubkey: pub,
          signature: sig
        })
      });
      const data = await res.json();
      if (!res.ok || !data.ok) throw new Error(data.error || "Ed25519 signature rejected");
      state.currentAccount = data.account;
      state.sessionToken = data.token;
      saveLocalPersistence();
      updateHeaderAuthUi();
      await fetchLiveStats();
      if (state.view === "locker") loadLockerView();
      closePairModal();
      showToast("Authenticated via Ed25519 Key!");
    } catch (err) {
      if (st) { st.textContent = err.message; st.style.color = "#fb7185"; }
    }
  });

  document.getElementById("legacyModeSwitch")?.addEventListener("click", () => {
    state.legacyRegisterMode = !state.legacyRegisterMode;
    document.getElementById("legacySubmitBtn").textContent = state.legacyRegisterMode ? "Create Handle" : "Sign In";
    document.getElementById("legacyModeSwitch").textContent = state.legacyRegisterMode ? "Have a handle? Sign In" : "Need an account? Register";
  });

  document.getElementById("legacyLoginForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const username = document.getElementById("legacyUserInput")?.value.trim();
    const password = document.getElementById("legacyPassInput")?.value;
    const st = document.getElementById("legacyAuthStatus");
    try {
      const res = await fetch("/api/stats", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({
          action: state.legacyRegisterMode ? "register" : "login",
          username,
          password
        })
      });
      const data = await res.json();
      if (!res.ok || !data.ok) throw new Error(data.error || "Auth failed");
      state.currentAccount = data.account;
      state.sessionToken = data.token;
      saveLocalPersistence();
      updateHeaderAuthUi();
      await fetchLiveStats();
      if (state.view === "locker") loadLockerView();
      closePairModal();
      showToast(`Signed in as ${data.account.username}`);
    } catch (err) {
      if (st) { st.textContent = err.message; st.style.color = "#fb7185"; }
    }
  });

  // Admin Event Modal
  document.getElementById("openAdminEventsBtn")?.addEventListener("click", () => {
    document.getElementById("adminModal")?.classList.remove("hidden");
  });
  document.getElementById("closeAdminBtn")?.addEventListener("click", () => {
    document.getElementById("adminModal")?.classList.add("hidden");
  });
  ["pairModal", "adminModal"].forEach((mid) => {
    const bd = document.getElementById(mid);
    bd?.addEventListener("click", (e) => {
      if (e.target === bd) bd.classList.add("hidden");
    });
  });
  document.addEventListener("keydown", (e) => {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "k") {
      e.preventDefault();
      if (state.cmdPaletteOpen) closeCmdPalette();
      else openCmdPalette();
      return;
    }
    if (e.key === "Escape") {
      closeCmdPalette();
      closeMobileRail();
      closePairModal();
      document.getElementById("adminModal")?.classList.add("hidden");
    }
  });
  document.getElementById("adminEventForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const event_id = document.getElementById("adminEventId")?.value;
    const override_mode = document.getElementById("adminEventOverride")?.value;
    const existing = state.liveEvents.find((ev) => ev.event_id === event_id) || {};
    const title = document.getElementById("adminEventTitle")?.value.trim() || existing.title || event_id;
    const description = document.getElementById("adminEventDesc")?.value.trim() || existing.description || "";
    const admin_secret = document.getElementById("adminSecretInput")?.value.trim();
    const hdrs = authHeaders({ "Content-Type": "application/json" });
    if (admin_secret) hdrs["X-Admin-Key"] = admin_secret;
    try {
      const res = await fetch("/api/events", {
        method: "POST",
        headers: hdrs,
        body: JSON.stringify({
          event_id,
          override_mode,
          title,
          description,
          nameplate_id: existing.nameplate_id ?? 56,
          start_utc: existing.start_utc || "01-01",
          end_utc: existing.end_utc || "12-31",
          admin_key: admin_secret
        })
      });
      const data = await res.json();
      if (!res.ok || !data.ok) throw new Error(data.error || "Override failed");
      document.getElementById("adminModal")?.classList.add("hidden");
      await fetchLiveEvents();
      showToast("Admin event override pushed.");
    } catch (err) {
      showToast(err.message, true);
    }
  });

  // Asset Pack Submission Form
  document.getElementById("submitPackForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const msg = document.getElementById("packSubmitMsg");
    if (!state.sessionToken) {
      if (msg) { msg.textContent = "Sign in first to submit an asset pack."; msg.style.color = "#fb7185"; }
      return;
    }
    try {
      const res = await fetch("/api/packs", {
        method: "POST",
        headers: authHeaders({ "Content-Type": "application/json" }),
        body: JSON.stringify({
          action: "submit",
          pack_id: document.getElementById("packSubmitId")?.value.trim(),
          title: document.getElementById("packSubmitTitle")?.value.trim(),
          version: document.getElementById("packSubmitVersion")?.value.trim(),
          category: document.getElementById("packSubmitCategory")?.value,
          download_url: document.getElementById("packSubmitUrl")?.value.trim(),
          sha256: document.getElementById("packSubmitSha256")?.value.trim(),
          size_bytes: Number(document.getElementById("packSubmitSizeBytes")?.value || 0),
          tag_count: Number(document.getElementById("packSubmitTags")?.value || 0),
          description: document.getElementById("packSubmitDesc")?.value.trim()
        })
      });
      const data = await res.json();
      if (!res.ok || !data.ok) throw new Error(data.error || "Submission failed");
      if (msg) { msg.textContent = data.message || "Submitted for review!"; msg.style.color = "#34d399"; }
      e.target.reset();
      await fetchAssetPacks();
    } catch (err) {
      if (msg) { msg.textContent = err.message; msg.style.color = "#fb7185"; }
    }
  });

  // Workshop subtab switch + Overlay Theme Submission Form
  document.querySelectorAll("#packsWorkshopSubbar [data-workshopsub]").forEach((btn) => {
    btn.addEventListener("click", () => {
      setWorkshopSub(btn.getAttribute("data-workshopsub") || "packs");
      fetchOverlayThemes();
    });
  });

  document.querySelectorAll("#themesKindFilterBar [data-themekind]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.themesKindFilter = btn.getAttribute("data-themekind") || "all";
      document.querySelectorAll("#themesKindFilterBar [data-themekind]").forEach((b) => b.classList.toggle("active", b === btn));
      renderThemesView();
    });
  });

  document.getElementById("themeSubmitKind")?.addEventListener("change", (e) => {
    const isFce = e.target.value === "faberce_ui";
    const sizeInp = document.getElementById("themeSubmitSizeBytes");
    const uiMapInp = document.getElementById("themeSubmitUiMap");
    if (sizeInp) {
      sizeInp.max = isFce ? "134217728" : "15728640";
      sizeInp.placeholder = isFce
        ? "Exact ZIP Size in Bytes (<= 134217728)"
        : "Exact ZIP Size in Bytes (<= 15728640)";
    }
    uiMapInp?.classList.toggle("hidden", !isFce);
  });

  document.getElementById("submitThemeForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const msg = document.getElementById("themeSubmitMsg");
    if (!state.sessionToken) {
      if (msg) { msg.textContent = "Sign in first to submit a theme."; msg.style.color = "#fb7185"; }
      return;
    }
    try {
      const themeKind = document.getElementById("themeSubmitKind")?.value || "overlay";
      const res = await fetch("/api/themes", {
        method: "POST",
        headers: authHeaders({ "Content-Type": "application/json" }),
        body: JSON.stringify({
          action: "submit",
          theme_kind: themeKind,
          ui_map_name: themeKind === "faberce_ui" ? (document.getElementById("themeSubmitUiMap")?.value.trim() || "") : "",
          theme_id: document.getElementById("themeSubmitId")?.value.trim(),
          title: document.getElementById("themeSubmitTitle")?.value.trim(),
          version: document.getElementById("themeSubmitVersion")?.value.trim(),
          primary_color: document.getElementById("themeSubmitPrimary")?.value || "#5EC8FA",
          accent_color: document.getElementById("themeSubmitAccent")?.value || "#F5A623",
          download_url: document.getElementById("themeSubmitUrl")?.value.trim(),
          sha256: document.getElementById("themeSubmitSha256")?.value.trim(),
          size_bytes: Number(document.getElementById("themeSubmitSizeBytes")?.value || 0),
          description: document.getElementById("themeSubmitDesc")?.value.trim()
        })
      });
      const data = await res.json();
      if (!res.ok || !data.ok) throw new Error(data.error || "Theme submission failed");
      if (msg) { msg.textContent = data.message || "Submitted for admin review!"; msg.style.color = "#34d399"; }
      e.target.reset();
      document.getElementById("themeSubmitUiMap")?.classList.add("hidden");
      await fetchOverlayThemes();
    } catch (err) {
      if (msg) { msg.textContent = err.message; msg.style.color = "#fb7185"; }
    }
  });

  // Web Locker Handlers
  document.querySelectorAll("#lockerCatTabs [data-lockercat]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.locker.cat = btn.getAttribute("data-lockercat") || "emblems";
      document.querySelectorAll("#lockerCatTabs [data-lockercat]").forEach((b) => b.classList.toggle("active", b === btn));
      renderLockerView();
    });
  });
  document.querySelectorAll("#lockerSeasonFilters [data-lseason]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.locker.seasonFilter = btn.getAttribute("data-lseason") || "all";
      document.querySelectorAll("#lockerSeasonFilters [data-lseason]").forEach((b) => b.classList.toggle("active", b === btn));
      renderLockerView();
    });
  });
  document.getElementById("lockerSearchInput")?.addEventListener("input", (e) => {
    state.locker.search = String(e.target.value || "").trim().toLowerCase();
    renderLockerGridOnly();
  });
  document.getElementById("lockerRefreshBtn")?.addEventListener("click", () => loadLockerView(true));
  document.getElementById("lockerSignInCta")?.addEventListener("click", openPairModal);
  document.getElementById("lockerSaveBtn")?.addEventListener("click", saveLockerCosmetics);
  document.getElementById("lockerResetBtn")?.addEventListener("click", () => {
    if (state.locker.equipped) applyEquippedToLockerDraft(state.locker.equipped);
    else {
      state.locker.draft = {
        fg: 0, bg: 1, toggle: 1, c1: 11, c2: 0, c3: 3, nameplate: 0,
        species: 0, elite_preset: 0, spartan_preset: 0,
        armor_primary: 10, armor_secondary: 5, armor_visor: 5,
        armor_regions: [0, 0, 0, 0, 0, 0, 0, 0],
        visor_style: 0, armor_fx: 0, weapon_skin: 0, armor_skin: 0,
        clan_tag: "", country_idx: 0
      };
    }
    state.locker.dirty = false;
    renderLockerView();
  });
  document.getElementById("lockerSecToggleBtn")?.addEventListener("click", () => {
    state.locker.draft.toggle = state.locker.draft.toggle ? 0 : 1;
    state.locker.dirty = true;
    renderLockerView();
  });
}

function applyEquippedToLockerDraft(eq) {
  if (!eq || typeof eq !== "object") return;
  const e = eq.emblem || {};
  const a = eq.armor_loadout || {};
  const regs = Array.isArray(a.regions)
    ? a.regions.slice(0, 8).map((x) => Math.max(0, Math.min(15, Number(x || 0))))
    : [0, 0, 0, 0, 0, 0, 0, 0];
  while (regs.length < 8) regs.push(0);
  state.locker.draft = {
    fg: Number(e.fg ?? 0),
    bg: Number(e.bg ?? 1),
    toggle: Number(e.toggle ?? 1) ? 1 : 0,
    c1: Number(e.c1 ?? 11),
    c2: Number(e.c2 ?? 0),
    c3: Number(e.c3 ?? 3),
    nameplate: Number(e.nameplate ?? 0),
    species: Number(a.species ?? 0) === 1 ? 1 : 0,
    elite_preset: Math.max(0, Math.min(4, Number(a.elite_preset ?? 0))),
    spartan_preset: Math.max(0, Math.min(4, Number(a.spartan_preset ?? 0))),
    armor_primary: Math.max(0, Math.min(17, Number(a.primary_color ?? 10))),
    armor_secondary: Math.max(0, Math.min(17, Number(a.secondary_color ?? 5))),
    armor_visor: Math.max(0, Math.min(17, Number(a.visor_color ?? 5))),
    armor_regions: regs,
    visor_style: Number(a.visor_style ?? 0),
    armor_fx: Number(a.armor_fx ?? 0),
    weapon_skin: Number(a.weapon_skin ?? 0),
    armor_skin: Number(a.armor_skin ?? 0),
    clan_tag: String(eq.clan_tag || ""),
    country_idx: Number(eq.country_idx ?? 0)
  };
  state.locker.cosmetics_rev = Number(eq.cosmetics_rev || 0);
}

function lockerIsSignedIn() {
  return Boolean(state.currentAccount && state.sessionToken);
}

function handleExpiredWebSession() {
  state.currentAccount = null;
  state.sessionToken = "";
  saveLocalPersistence();
  updateHeaderAuthUi();
  openPairModal();
}

function lockerIsUnlocked(kind, id, seasonItem) {
  const L = state.locker;
  if (!seasonItem || Number(seasonItem.cost_cr || 0) <= 0) {
    if (kind === "emblem" && id < 164) return true;
    if (kind === "visor" && id < 4) return true;
    if (kind === "fx" && id < 4) return true;
    if (kind === "wskin" && id < 4) return true;
    if (kind === "askin" && id < 4) return true;
    if (kind === "np" && id < 84) return true;
    return false;
  }
  if (L.unlockedIds.has(seasonItem.item_id)) return true;
  if (kind === "emblem") return L.unlockedEmblemIds.has(id);
  if (kind === "np") return L.unlockedNpIds.has(id);
  if (kind === "visor") return L.unlockedVisorIds.has(id);
  if (kind === "fx") return L.unlockedFxIds.has(id);
  if (kind === "wskin") return L.unlockedWskinIds.has(id);
  if (kind === "askin") return L.unlockedAskinIds.has(id);
  return false;
}

function lockerDraftHasLockedSelection() {
  const L = state.locker;
  const d = L.draft;
  const checks = [
    ["emblem", d.fg, L.catalog.find((it) => it.emblem_id === d.fg)],
    ["np", d.nameplate, L.catalog.find((it) => it.np_id === d.nameplate)],
    ["visor", d.visor_style, L.catalog.find((it) => it.visor_id === d.visor_style)],
    ["fx", d.armor_fx, L.catalog.find((it) => it.fx_id === d.armor_fx)],
    ["wskin", d.weapon_skin, L.catalog.find((it) => it.wskin_id === d.weapon_skin)],
    ["askin", d.armor_skin, L.catalog.find((it) => it.askin_id === d.armor_skin)]
  ];
  for (const [k, id, sItem] of checks) {
    if (sItem && !lockerIsUnlocked(k, id, sItem)) return sItem;
  }
  return null;
}

async function loadLockerView(force = false) {
  const L = state.locker;
  if (L.loading && !force) return;
  L.loading = true;
  try {
    const pid = getActiveOwnedPlayerId();
    const qs = pid ? `?player_id=${encodeURIComponent(pid)}` : "";
    const res = await fetch(`/api/seasons${qs}`, { cache: "no-store", headers: authHeaders() });
    const data = await res.json();
    if (res.ok && data.ok) {
      L.seasons = Array.isArray(data.seasons) ? data.seasons : [];
      L.catalog = Array.isArray(data.catalog) ? data.catalog : [];
      L.wallet = data.wallet || { credits_balance: 0, lifetime_earned: 0, lifetime_spent: 0 };
      L.unlockedIds = new Set(data.unlocked_ids || []);
      L.unlockedNpIds = new Set(data.unlocked_np_ids || []);
      L.unlockedEmblemIds = new Set(data.unlocked_emblem_ids || []);
      L.unlockedVisorIds = new Set(data.unlocked_visor_ids || []);
      L.unlockedFxIds = new Set(data.unlocked_fx_ids || []);
      L.unlockedWskinIds = new Set(data.unlocked_wskin_ids || []);
      L.unlockedAskinIds = new Set(data.unlocked_askin_ids || []);
      L.equipped = data.equipped || null;
      if (!L.dirty && L.equipped) {
        applyEquippedToLockerDraft(L.equipped);
      }
      L.loaded = true;
    }
  } catch (_) {}
  L.loading = false;
  if (state.view === "locker") renderLockerView();
}

async function unlockLockerItem(seasonItem) {
  if (!seasonItem) return;
  if (!lockerIsSignedIn()) {
    openPairModal();
    return;
  }
  try {
    const pid = getActiveOwnedPlayerId();
    const res = await fetch("/api/seasons", {
      method: "POST",
      headers: authHeaders({ "Content-Type": "application/json" }),
      body: JSON.stringify({ action: "unlock", item_id: seasonItem.item_id, player_id: pid || undefined })
    });
    const data = await res.json();
    if (res.status === 401 && state.sessionToken) {
      handleExpiredWebSession();
      throw new Error("Your session has expired. Please sign in again.");
    }
    if (!res.ok || !data.ok) throw new Error(data.error || "Unlock failed");
    const L = state.locker;
    L.wallet = data.wallet || L.wallet;
    L.unlockedIds = new Set(data.unlocked_ids || []);
    L.unlockedNpIds = new Set(data.unlocked_np_ids || []);
    L.unlockedEmblemIds = new Set(data.unlocked_emblem_ids || []);
    L.unlockedVisorIds = new Set(data.unlocked_visor_ids || []);
    L.unlockedFxIds = new Set(data.unlocked_fx_ids || []);
    L.unlockedWskinIds = new Set(data.unlocked_wskin_ids || []);
    L.unlockedAskinIds = new Set(data.unlocked_askin_ids || []);
    if (seasonItem.emblem_id != null) L.draft.fg = seasonItem.emblem_id;
    else if (seasonItem.np_id != null) L.draft.nameplate = seasonItem.np_id;
    else if (seasonItem.visor_id != null) L.draft.visor_style = seasonItem.visor_id;
    else if (seasonItem.fx_id != null) L.draft.armor_fx = seasonItem.fx_id;
    else if (seasonItem.wskin_id != null) L.draft.weapon_skin = seasonItem.wskin_id;
    else if (seasonItem.askin_id != null) L.draft.armor_skin = seasonItem.askin_id;
    L.dirty = true;
    renderLockerView();
    showToast(`Unlocked ${seasonItem.name} (-${seasonItem.cost_cr} cR)! Click Save & Sync to equip.`);
  } catch (err) {
    showToast(err.message, true);
  }
}

async function saveLockerCosmetics() {
  const L = state.locker;
  if (!lockerIsSignedIn()) {
    openPairModal();
    return;
  }
  const lockedSel = lockerDraftHasLockedSelection();
  if (lockedSel) {
    showToast(`Unlock ${lockedSel.name} (${lockedSel.cost_cr} cR) before saving.`, true);
    return;
  }
  if (L.saving) return;
  L.saving = true;
  renderLockerPreview();
  try {
    const pid = getActiveOwnedPlayerId();
    const d = L.draft;
    const res = await fetch("/api/social", {
      method: "POST",
      headers: authHeaders({ "Content-Type": "application/json" }),
      body: JSON.stringify({
        action: "update_cosmetics",
        player_id: pid || undefined,
        emblem: {
          fg: d.fg, bg: d.bg, toggle: d.toggle, c1: d.c1, c2: d.c2, c3: d.c3, nameplate: d.nameplate
        },
        armor_loadout: {
          species: d.species ? 1 : 0,
          elite_preset: d.elite_preset,
          spartan_preset: d.spartan_preset,
          primary_color: d.armor_primary,
          secondary_color: d.armor_secondary,
          visor_color: d.armor_visor,
          regions: Array.isArray(d.armor_regions) ? d.armor_regions.slice(0, 8) : [0, 0, 0, 0, 0, 0, 0, 0],
          visor_style: d.visor_style,
          armor_fx: d.armor_fx,
          weapon_skin: d.weapon_skin,
          armor_skin: d.armor_skin
        },
        clan_tag: d.clan_tag,
        country_idx: d.country_idx
      })
    });
    const data = await res.json();
    if (res.status === 401 && state.sessionToken) {
      handleExpiredWebSession();
      throw new Error("Your session has expired. Please sign in again.");
    }
    if (!res.ok || !data.ok) throw new Error(data.error || "Save failed");
    L.equipped = {
      player_id: data.player_id,
      cosmetics_rev: data.cosmetics_rev,
      emblem: data.emblem,
      armor_loadout: data.armor_loadout,
      clan_tag: data.clan_tag,
      country_idx: data.country_idx
    };
    L.cosmetics_rev = Number(data.cosmetics_rev || 0);
    L.dirty = false;
    const owned = state.rawPlayers.find((p) => p.player_id === data.player_id);
    if (owned) {
      owned.emblem_data = data.emblem;
      owned.nameplate_id = data.emblem.nameplate;
      owned.armor_loadout = data.armor_loadout;
      owned.clan_tag = data.clan_tag;
      owned.country_code_idx = data.country_idx;
    }
    updateHeaderAuthUi();
    showToast(`Cosmetics saved (rev #${L.cosmetics_rev}) — syncing to FaberOnline!`);
  } catch (err) {
    showToast(err.message, true);
  }
  L.saving = false;
  renderLockerView();
}

function renderLockerPreview() {
  const L = state.locker;
  const d = L.draft;
  const signedIn = lockerIsSignedIn();
  const crEl = document.getElementById("lockerCreditsVal");
  if (crEl) crEl.textContent = `${formatNumber(L.wallet?.credits_balance || 0)} cR`;
  const topCr = document.getElementById("topbarCreditsChip");
  if (topCr && signedIn) topCr.textContent = `${formatNumber(L.wallet?.credits_balance || 0)} cR`;
  document.getElementById("lockerAuthNotice")?.classList.toggle("hidden", signedIn);

  const np = getNameplateTheme(d.nameplate);
  const ctry = COUNTRY_FLAGS[d.country_idx] || COUNTRY_FLAGS[0];
  const card = document.getElementById("lockerPreviewCard");
  if (card) {
    card.style.cssText = `${buildNameplateBgStyle(np, true)}border-color:${np.accent};`;
  }
  const embEl = document.getElementById("lockerPreviewEmblem");
  if (embEl) embEl.innerHTML = renderCustomEmblemSvg(d, 54);
  const tagName = state.currentAccount?.profile_name || state.currentAccount?.username || "Spartan";
  const tagEl = document.getElementById("lockerPreviewTag");
  if (tagEl) tagEl.textContent = d.clan_tag ? `[${d.clan_tag}] ${tagName}` : tagName;
  const subEl = document.getElementById("lockerPreviewSub");
  if (subEl) subEl.textContent = `${np.name} • ${ctry.name} (${ctry.code})`;

  const vs = VISOR_STYLES[d.visor_style] || VISOR_STYLES[0];
  const fx = ARMOR_EFFECTS[d.armor_fx] || ARMOR_EFFECTS[0];
  const ws = WEAPON_SKINS[d.weapon_skin] || WEAPON_SKINS[0];
  const as = ARMOR_SKINS[d.armor_skin] || ARMOR_SKINS[0];
  const bar = document.getElementById("lockerPreviewVisorBar");
  if (bar) bar.style.background = `linear-gradient(90deg, ${vs.lo}, ${vs.hi}, ${vs.lo})`;

  const chipsEl = document.getElementById("lockerActiveChips");
  if (chipsEl) {
    const isElite = Number(d.species) === 1;
    const presetObj = isElite
      ? (ELITE_PRESETS[d.elite_preset] || ELITE_PRESETS[0])
      : (SPARTAN_PRESETS[d.spartan_preset] || SPARTAN_PRESETS[0]);
    const armPriHex = HALO_EMBLEM_COLORS[d.armor_primary] || HALO_EMBLEM_COLORS[10];
    const armSecHex = HALO_EMBLEM_COLORS[d.armor_secondary] || HALO_EMBLEM_COLORS[5];
    const chips = [
      {
        lbl: isElite ? "Biped: Elite" : "Biped: Spartan",
        val: presetObj.name,
        bg: `linear-gradient(135deg, ${armPriHex}, ${armSecHex})`
      },
      { lbl: "Visor", val: vs.name, bg: `linear-gradient(135deg, ${vs.hi}, ${vs.lo})` },
      { lbl: "Armor FX", val: fx.name, bg: `linear-gradient(135deg, ${fx.hi}, ${fx.lo})` },
      { lbl: "Weapon Skin", val: ws.name, bg: `linear-gradient(135deg, ${ws.hi}, ${ws.lo})` },
      { lbl: "Armor Skin", val: as.name, bg: `linear-gradient(135deg, ${as.hi}, ${as.lo})` }
    ];
    chipsEl.innerHTML = chips.map((c) => `
      <div class="locker-chip-box">
        <span class="locker-chip-swatch" style="background:${c.bg};"></span>
        <div class="locker-chip-meta">
          <div class="locker-chip-lbl">${c.lbl}</div>
          <div class="locker-chip-val">${escapeHtml(c.val)}</div>
        </div>
      </div>
    `).join("");
  }

  const revEl = document.getElementById("lockerRevTag");
  if (revEl) revEl.textContent = L.cosmetics_rev ? `REV #${L.cosmetics_rev}` : "UNSYNCED DRAFT";
  const saveBtn = document.getElementById("lockerSaveBtn");
  const lockedSel = lockerDraftHasLockedSelection();
  if (saveBtn) {
    saveBtn.disabled = !signedIn || L.saving || Boolean(lockedSel);
    saveBtn.textContent = L.saving ? "Saving..." : (lockedSel ? `Locked: ${lockedSel.name}` : "Save & Sync to Desktop");
  }
  const stEl = document.getElementById("lockerSyncStatus");
  if (stEl) {
    if (!signedIn) stEl.textContent = "Sign in to save loadout & sync to FaberOnline / FaberOnlineLite.";
    else if (lockedSel) stEl.innerHTML = `<span style="color:var(--gold);">Previewing locked item (${escapeHtml(lockedSel.name)}). Unlock for ${lockedSel.cost_cr} cR or pick an owned item to save.</span>`;
    else if (L.dirty) stEl.innerHTML = `<span style="color:var(--cyan-bright);">Unsaved changes — click Save &amp; Sync to push to desktop &amp; games.</span>`;
    else stEl.innerHTML = `<span style="color:var(--emerald);">Synced cleanly (${L.cosmetics_rev ? `rev #${L.cosmetics_rev}` : "ready"}).</span>`;
  }

  const embCtrls = document.getElementById("lockerEmblemControls");
  if (embCtrls) embCtrls.classList.toggle("hidden", L.cat !== "emblems");
  const secBtn = document.getElementById("lockerSecToggleBtn");
  if (secBtn) {
    secBtn.textContent = `Secondary Layer: ${d.toggle ? "ON" : "OFF"}`;
    secBtn.classList.toggle("active", Boolean(d.toggle));
  }
  const bgEl = document.getElementById("lockerBgPicker");
  if (bgEl) {
    bgEl.innerHTML = EMBLEM_BG_NAMES.map((nm, i) => `
      <button type="button" class="pill ${d.bg === i ? "active" : ""}" data-lbg="${i}">${escapeHtml(nm)}</button>
    `).join("");
    bgEl.querySelectorAll("[data-lbg]").forEach((b) => {
      b.addEventListener("click", () => {
        L.draft.bg = Number(b.getAttribute("data-lbg") || 0);
        L.dirty = true;
        renderLockerView();
      });
    });
  }
  [["lockerC1Swatches", "c1"], ["lockerC2Swatches", "c2"], ["lockerC3Swatches", "c3"]].forEach(([id, key]) => {
    const row = document.getElementById(id);
    if (!row) return;
    row.innerHTML = HALO_EMBLEM_COLORS.map((hex, idx) => `
      <button type="button" class="locker-swatch-btn ${d[key] === idx ? "active" : ""}" style="background:${hex};" data-lcol="${idx}" title="#${idx}"></button>
    `).join("");
    row.querySelectorAll("[data-lcol]").forEach((b) => {
      b.addEventListener("click", () => {
        L.draft[key] = Number(b.getAttribute("data-lcol") || 0);
        L.dirty = true;
        renderLockerView();
      });
    });
  });
}

function renderLockerGridOnly() {
  const L = state.locker;
  const d = L.draft;
  const grid = document.getElementById("lockerGrid");
  if (!grid) return;
  const sf = L.seasonFilter;
  const q = L.search;

  const seasonMatches = (seasonNum, owned) => {
    if (sf === "owned") return owned;
    if (sf === "base") return seasonNum === 0;
    if (sf === "1" || sf === "2" || sf === "3") return seasonNum === Number(sf);
    return true;
  };

  if (L.cat === "biped") {
    const isElite = Number(d.species) === 1;
    const presetList = isElite ? ELITE_PRESETS : SPARTAN_PRESETS;
    const activePresetId = isElite ? d.elite_preset : d.spartan_preset;
    const priName = HALO_COLOR_NAMES[d.armor_primary] || "Cobalt";
    const secName = HALO_COLOR_NAMES[d.armor_secondary] || "Yellow";
    const visName = HALO_COLOR_NAMES[d.armor_visor] || "Yellow";
    grid.innerHTML = `
      <div class="sub-card" style="grid-column:1/-1;display:flex;flex-direction:column;gap:14px;">
        <div style="font-family:var(--font-display);font-weight:700;color:var(--cyan-bright);font-size:1.05rem;">PLAYABLE BIPED SPECIES (FABERCE &amp; OPENFORGE)</div>
        <div style="font-size:0.82rem;color:var(--text-dim);">
          Renders across <strong>FaberCE</strong> &amp; <strong>OpenForge</strong>: uses your custom Primary/Secondary colors in FFA Slayer, Forge, Co-op &amp; Firefight, and preserves Red/Blue team armor in Team games while keeping your chosen Spartan or Elite biped.
        </div>
        <div style="display:grid;grid-template-columns:repeat(auto-fit,minmax(210px,1fr));gap:10px;">
          <button type="button" class="pill ${!isElite ? "active" : ""}" data-lspecies="0" style="justify-content:flex-start;flex-direction:column;align-items:flex-start;gap:4px;padding:12px;text-align:left;">
            <strong style="font-family:var(--font-display);font-size:0.98rem;">SPARTAN-II (MJOLNIR MK-V)</strong>
            <span style="font-size:0.75rem;opacity:0.85;">Classic UNSC Spartan armor with modular variants</span>
          </button>
          <button type="button" class="pill ${isElite ? "active" : ""}" data-lspecies="1" style="justify-content:flex-start;flex-direction:column;align-items:flex-start;gap:4px;padding:12px;text-align:left;">
            <strong style="font-family:var(--font-display);font-size:0.98rem;">SANGHEILI ELITE (COVENANT)</strong>
            <span style="font-size:0.75rem;opacity:0.85;">Auto-extracted locally from campaign donor maps (b40/a30)</span>
          </button>
        </div>

        <div style="font-family:var(--font-display);font-weight:700;color:var(--cyan-bright);font-size:0.98rem;">${isElite ? "SANGHEILI ELITE RANK / PRESET" : "SPARTAN-II ARMOR PRESET"}</div>
        <div style="display:flex;flex-wrap:wrap;gap:8px;">
          ${presetList.map((p) => `
            <button type="button" class="pill ${activePresetId === p.id ? "active" : ""}" data-lpreset="${p.id}">${escapeHtml(p.name)}</button>
          `).join("")}
        </div>

        <div>
          <div class="locker-ctl-lbl">Armor Primary (Slayer / FFA) &mdash; ${escapeHtml(priName)}</div>
          <div class="locker-swatch-row">
            ${HALO_EMBLEM_COLORS.map((hex, idx) => `
              <button type="button" class="locker-swatch-btn ${d.armor_primary === idx ? "active" : ""}" style="background:${hex};" data-larmcol="armor_primary:${idx}" title="${escapeHtml(HALO_COLOR_NAMES[idx] || `#${idx}`)}"></button>
            `).join("")}
          </div>
        </div>
        <div>
          <div class="locker-ctl-lbl">Armor Secondary &mdash; ${escapeHtml(secName)}</div>
          <div class="locker-swatch-row">
            ${HALO_EMBLEM_COLORS.map((hex, idx) => `
              <button type="button" class="locker-swatch-btn ${d.armor_secondary === idx ? "active" : ""}" style="background:${hex};" data-larmcol="armor_secondary:${idx}" title="${escapeHtml(HALO_COLOR_NAMES[idx] || `#${idx}`)}"></button>
            `).join("")}
          </div>
        </div>
        <div>
          <div class="locker-ctl-lbl">Armor Visor / Plasma Glow &mdash; ${escapeHtml(visName)}</div>
          <div class="locker-swatch-row">
            ${HALO_EMBLEM_COLORS.map((hex, idx) => `
              <button type="button" class="locker-swatch-btn ${d.armor_visor === idx ? "active" : ""}" style="background:${hex};" data-larmcol="armor_visor:${idx}" title="${escapeHtml(HALO_COLOR_NAMES[idx] || `#${idx}`)}"></button>
            `).join("")}
          </div>
        </div>
      </div>
    `;
    grid.querySelectorAll("[data-lspecies]").forEach((b) => {
      b.addEventListener("click", () => {
        L.draft.species = Number(b.getAttribute("data-lspecies") || 0) === 1 ? 1 : 0;
        L.dirty = true;
        renderLockerView();
      });
    });
    grid.querySelectorAll("[data-lpreset]").forEach((b) => {
      b.addEventListener("click", () => {
        const pid = Number(b.getAttribute("data-lpreset") || 0);
        const list = Number(L.draft.species) === 1 ? ELITE_PRESETS : SPARTAN_PRESETS;
        const p = list[pid] || list[0];
        if (Number(L.draft.species) === 1) L.draft.elite_preset = p.id;
        else L.draft.spartan_preset = p.id;
        L.draft.armor_primary = p.primary;
        L.draft.armor_secondary = p.secondary;
        L.draft.armor_visor = p.visor;
        L.draft.armor_regions = p.regions.slice(0, 8);
        L.dirty = true;
        renderLockerView();
      });
    });
    grid.querySelectorAll("[data-larmcol]").forEach((b) => {
      b.addEventListener("click", () => {
        const [field, rawIdx] = String(b.getAttribute("data-larmcol") || "").split(":");
        if (field && rawIdx !== undefined) {
          L.draft[field] = Math.max(0, Math.min(17, Number(rawIdx || 0)));
          L.dirty = true;
          renderLockerView();
        }
      });
    });
    return;
  }

  if (L.cat === "clan") {
    const curCtry = COUNTRY_FLAGS[d.country_idx] || COUNTRY_FLAGS[0];
    grid.innerHTML = `
      <div class="sub-card" style="grid-column:1/-1;display:flex;flex-direction:column;gap:12px;">
        <div style="font-family:var(--font-display);font-weight:700;color:var(--cyan-bright);font-size:1.05rem;">CLAN SERVICE TAG (MAX 4 CHARS)</div>
        <div style="display:flex;gap:10px;align-items:center;flex-wrap:wrap;">
          <input type="text" id="lockerClanInput" maxlength="4" value="${escapeHtml(d.clan_tag)}" placeholder="UNSC" style="width:140px;background:#050b16;border:1px solid var(--border);border-radius:6px;color:#fff;padding:9px 12px;font-family:var(--font-mono);text-transform:uppercase;letter-spacing:0.15em;" />
          <span style="font-size:0.8rem;color:var(--text-dim);">Shown alongside your Gamertag in FaberOnline, FaberCE, OpenForge &amp; halostats.cc.</span>
        </div>
        <div style="font-family:var(--font-display);font-weight:700;color:var(--cyan-bright);font-size:1.05rem;margin-top:6px;">NATIONAL FLAG (${escapeHtml(curCtry.name)})</div>
        <div style="display:grid;grid-template-columns:repeat(auto-fill,minmax(145px,1fr));gap:8px;">
          ${COUNTRY_FLAGS.map((c, idx) => `
            <button type="button" class="pill ${d.country_idx === idx ? "active" : ""}" data-lctry="${idx}" style="justify-content:flex-start;gap:8px;padding:8px 10px;">
              <span style="display:inline-block;width:18px;height:12px;border-radius:2px;background:${c.grad};border:1px solid rgba(255,255,255,0.25);"></span>
              <span>${escapeHtml(c.code)} &bull; ${escapeHtml(c.name)}</span>
            </button>
          `).join("")}
        </div>
      </div>
    `;
    document.getElementById("lockerClanInput")?.addEventListener("input", (e) => {
      L.draft.clan_tag = String(e.target.value || "").toUpperCase().replace(/[^A-Z0-9_-]/g, "").slice(0, 4);
      L.dirty = true;
      renderLockerPreview();
    });
    grid.querySelectorAll("[data-lctry]").forEach((b) => {
      b.addEventListener("click", () => {
        L.draft.country_idx = Number(b.getAttribute("data-lctry") || 0);
        L.dirty = true;
        renderLockerView();
      });
    });
    return;
  }

  let items = [];
  if (L.cat === "emblems") {
    for (let id = 0; id < 196; id++) {
      const sItem = L.catalog.find((it) => it.emblem_id === id) || null;
      const season = sItem ? Number(sItem.season) : (id >= 164 ? 2 : 0);
      const name = (sItem && sItem.name) || getEmblemFgName(id);
      const owned = lockerIsUnlocked("emblem", id, sItem);
      if (!seasonMatches(season, owned)) continue;
      if (q && !name.toLowerCase().includes(q)) continue;
      items.push({ kind: "emblem", id, name, season, cost: sItem ? Number(sItem.cost_cr || 0) : 0, owned, sItem, equipped: d.fg === id });
    }
  } else if (L.cat === "nameplates") {
    const npIds = [];
    for (let id = 0; id < 84; id++) npIds.push(id);
    for (let id = 100; id <= 180; id++) npIds.push(id);
    for (const id of npIds) {
      const sItem = L.catalog.find((it) => it.np_id === id) || null;
      const season = sItem ? Number(sItem.season) : (id >= 157 ? 2 : (id >= 100 ? 1 : 0));
      const np = getNameplateTheme(id);
      const name = (sItem && sItem.name) || np.name;
      const owned = lockerIsUnlocked("np", id, sItem);
      if (!seasonMatches(season, owned)) continue;
      if (q && !name.toLowerCase().includes(q)) continue;
      items.push({ kind: "np", id, name, season, cost: sItem ? Number(sItem.cost_cr || 0) : 0, owned, sItem, np, equipped: d.nameplate === id });
    }
  } else if (L.cat === "visors" || L.cat === "fx" || L.cat === "wskins" || L.cat === "askins") {
    const list = L.cat === "visors" ? VISOR_STYLES : (L.cat === "fx" ? ARMOR_EFFECTS : (L.cat === "wskins" ? WEAPON_SKINS : ARMOR_SKINS));
    const kindKey = L.cat === "visors" ? "visor" : (L.cat === "fx" ? "fx" : (L.cat === "wskins" ? "wskin" : "askin"));
    const draftKey = L.cat === "visors" ? "visor_style" : (L.cat === "fx" ? "armor_fx" : (L.cat === "wskins" ? "weapon_skin" : "armor_skin"));
    const catalogKey = L.cat === "visors" ? "visor_id" : (L.cat === "fx" ? "fx_id" : (L.cat === "wskins" ? "wskin_id" : "askin_id"));
    const defSeason = (L.cat === "wskins" || L.cat === "askins") ? 3 : 2;
    for (const entry of list) {
      const sItem = L.catalog.find((it) => it[catalogKey] === entry.id) || null;
      const season = sItem ? Number(sItem.season) : (entry.id >= 4 ? defSeason : 0);
      const owned = lockerIsUnlocked(kindKey, entry.id, sItem);
      if (!seasonMatches(season, owned)) continue;
      if (q && !entry.name.toLowerCase().includes(q)) continue;
      items.push({ kind: kindKey, id: entry.id, name: entry.name, season, cost: sItem ? Number(sItem.cost_cr || 0) : 0, owned, sItem, entry, equipped: d[draftKey] === entry.id });
    }
  }

  if (!items.length) {
    grid.innerHTML = `<div class="sub-card" style="grid-column:1/-1;color:var(--text-dim);">No matching items for the selected filters.</div>`;
    return;
  }

  const crBal = Number(L.wallet?.credits_balance || 0);
  const signedIn = lockerIsSignedIn();
  grid.innerHTML = items.map((it) => {
    const seasonTag = it.season > 0 ? `S${it.season}` : "BASE";
    let visualHtml = "";
    if (it.kind === "emblem") {
      visualHtml = `<div style="display:flex;justify-content:center;padding:4px 0;">${renderCustomEmblemSvg({ ...d, fg: it.id }, 46)}</div>`;
    } else if (it.kind === "np") {
      visualHtml = `<div class="locker-np-thumb" style="${buildNameplateBgStyle(it.np, false)}"></div>`;
    } else {
      const hi = it.entry.hi || "#38bdf8";
      const lo = it.entry.lo || "#0f172a";
      visualHtml = `<div class="locker-paint-bar" style="background:linear-gradient(125deg, ${lo} 0%, ${hi} 55%, ${it.entry.spec || hi} 100%);"></div>`;
    }
    const statusBadge = it.equipped
      ? `<span class="locker-badge eq">SELECTED</span>`
      : (it.owned ? `<span class="locker-badge own">OWNED</span>` : `<span class="locker-badge lock">${it.cost} cR</span>`);
    const unlockBtn = (!it.owned && it.sItem)
      ? `<button type="button" class="btn-ghost" data-lunlock="${escapeHtml(it.sItem.item_id)}" style="padding:4px 8px;font-size:0.72rem;border-color:${crBal >= it.cost && signedIn ? "var(--gold)" : "rgba(148,163,184,0.3)"};color:${crBal >= it.cost && signedIn ? "var(--gold)" : "var(--text-muted)"};">${signedIn ? `Unlock (${it.cost} cR)` : "Sign In to Unlock"}</button>`
      : "";
    return `
      <div class="locker-item-card ${it.equipped ? "is-equipped" : ""} ${!it.owned ? "is-locked" : ""}" data-lpick-kind="${it.kind}" data-lpick-id="${it.id}">
        <div class="locker-item-top">
          <span class="panel-tag">${seasonTag}</span>
          ${statusBadge}
        </div>
        ${visualHtml}
        <div class="locker-item-title">${escapeHtml(it.name)}</div>
        ${unlockBtn}
      </div>
    `;
  }).join("");

  grid.querySelectorAll("[data-lpick-kind]").forEach((card) => {
    card.addEventListener("click", (ev) => {
      if (ev.target && ev.target.closest && ev.target.closest("[data-lunlock]")) return;
      const kind = card.getAttribute("data-lpick-kind");
      const id = Number(card.getAttribute("data-lpick-id") || 0);
      if (kind === "emblem") L.draft.fg = id;
      else if (kind === "np") L.draft.nameplate = id;
      else if (kind === "visor") L.draft.visor_style = id;
      else if (kind === "fx") L.draft.armor_fx = id;
      else if (kind === "wskin") L.draft.weapon_skin = id;
      else if (kind === "askin") L.draft.armor_skin = id;
      L.dirty = true;
      renderLockerView();
    });
  });

  grid.querySelectorAll("[data-lunlock]").forEach((btn) => {
    btn.addEventListener("click", (ev) => {
      ev.stopPropagation();
      const itemId = btn.getAttribute("data-lunlock");
      const sItem = L.catalog.find((it) => it.item_id === itemId);
      if (sItem) unlockLockerItem(sItem);
    });
  });
}

function renderLockerView() {
  const L = state.locker;
  const barsEl = document.getElementById("lockerSeasonBars");
  if (barsEl) {
    const seasons = L.seasons.length ? L.seasons : [
      { season: 1, title: "Season 1: Combat Evolved Archives", item_count: 57 },
      { season: 2, title: "Season 2: Installation 04 Reclaimer", item_count: 80 },
      { season: 3, title: "Season 3: The Silent Foundry", item_count: 24 }
    ];
    barsEl.innerHTML = seasons.map((s) => {
      const catInSeason = L.catalog.filter((it) => Number(it.season) === Number(s.season));
      const total = catInSeason.length || Number(s.item_count || 1);
      const owned = catInSeason.filter((it) => L.unlockedIds.has(it.item_id)).length;
      const pct = Math.min(100, Math.round((owned / Math.max(1, total)) * 100));
      return `
        <div class="locker-season-card">
          <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;">
            <strong style="font-family:var(--font-display);font-size:0.96rem;color:#fff;">${escapeHtml(s.title)}</strong>
            <span class="tabular" style="font-size:0.74rem;color:var(--cyan-bright);">${owned}/${total}</span>
          </div>
          <div class="locker-season-bar-track"><div class="locker-season-bar-fill" style="width:${pct}%;"></div></div>
        </div>
      `;
    }).join("");
  }
  renderLockerPreview();
  renderLockerGridOnly();
}

/* ---------- UNSC Waypoint Command Helpers ---------- */

function closeMobileRail() {
  document.getElementById("sidebarRail")?.classList.remove("open");
  document.getElementById("sidebarBackdrop")?.classList.add("hidden");
}

function renderHomeView() {
  renderSummaryKpis();
  const lobHost = document.getElementById("homeLobbiesList");
  if (lobHost) {
    const topLobbies = state.liveLobbies.slice(0, 3);
    lobHost.innerHTML = topLobbies.length
      ? topLobbies.map((l) => {
          const players = Number(l.players || 1);
          const maxP = Math.max(1, Number(l.max_players || 16));
          const pct = Math.min(100, Math.round((players / maxP) * 100));
          return `
            <div class="home-lobby-item">
              <div class="home-lobby-top">
                <span class="home-lobby-title">${escapeHtml(l.title || "Untitled Match")}</span>
                <span class="game-presence-badge">${escapeHtml(String(l.edition || "faberce").toUpperCase())}</span>
              </div>
              <div class="home-lobby-meta">
                <span>${escapeHtml(l.map_name || "Blood Gulch")} &bull; ${escapeHtml(l.gametype || "CTF")}</span>
                <span class="tabular" style="color:var(--emerald);font-weight:700;">${players}/${maxP}</span>
              </div>
              <div class="home-progress-track"><div class="home-progress-fill" style="width:${pct}%;"></div></div>
            </div>
          `;
        }).join("")
      : `<div class="sub-card" style="color:var(--text-dim);font-size:0.84rem;">No public lobbies broadcasting right now. Host from <strong>FaberOnline</strong>, <strong>FaberCE</strong>, or <strong>OpenForge</strong> to appear here live.</div>`;
  }

  const capHost = document.getElementById("homeFeaturedCapture");
  if (capHost) {
    const feat = state.fileshareItems.find((it) => {
      const b64 = String(it.image_b64 || "").trim();
      return b64.length > 0 && b64.length % 4 === 0 && /^[A-Za-z0-9+/]+={0,2}$/.test(b64) &&
        (b64.startsWith("iVBORw0K") || b64.startsWith("/9j/"));
    });
    if (feat) {
      const b64 = String(feat.image_b64 || "").trim();
      const mime = b64.startsWith("/9j/") ? "image/jpeg" : "image/png";
      capHost.innerHTML = `
        <img class="home-featured-img" src="data:${mime};base64,${b64}" alt="${escapeHtml(feat.title || "Capture")}" />
        <div class="home-featured-cap">
          <div style="font-weight:700;color:#fff;font-size:0.94rem;">${escapeHtml(feat.title || "F10 Capture")}</div>
          <div style="display:flex;justify-content:space-between;font-size:0.75rem;color:#cbd5e1;margin-top:2px;">
            <span>by ${escapeHtml(feat.gamertag || "Spartan")}</span>
            <span class="tabular" style="color:var(--gold);">&hearts; ${Number(feat.likes || 0)}</span>
          </div>
        </div>
      `;
    } else {
      capHost.innerHTML = `<div class="panel-body" style="color:var(--text-dim);font-size:0.84rem;">No F10 captures uploaded yet. Press <strong>F10</strong> in-game and share screenshots from FaberOnline.</div>`;
    }
  }

  const pulseHost = document.getElementById("homeDailyPulse");
  if (pulseHost) {
    const dayId = currentUtcDayId();
    const dailyIdx = [0, 1, 2].map((cat) => selectActiveChallengeIndices(cat, 0, dayId)[0]);
    const owner = state.rawPlayers.find((p) => isPlayerOwnedBySession(p)) || state.rawPlayers[0] || null;
    const chData = owner?.challenges?.daily || [];
    const liveEv = state.liveEvents.find((ev) => Boolean(ev.currently_active));
    pulseHost.innerHTML = `
      ${liveEv ? `<div class="sub-card emerald-border" style="padding:9px 11px;"><div class="kpi-lbl" style="color:var(--emerald);">ACTIVE EVENT</div><div style="font-weight:700;color:#fff;font-size:0.88rem;">${escapeHtml(liveEv.title || liveEv.event_id)}</div></div>` : ""}
      ${dailyIdx.map((idx) => {
        const def = CHALLENGE_POOL[idx % CHALLENGE_POOL.length];
        const prog = Array.isArray(chData) ? chData.find((e) => Number(e?.id) === def.id) : null;
        const cur = Number(prog?.progress ?? prog?.cur ?? 0);
        const tgt = Math.max(1, Number(prog?.target || def.target || 1));
        const pct = Math.min(100, Math.round((cur / tgt) * 100));
        return `
          <div style="display:flex;flex-direction:column;gap:4px;">
            <div style="display:flex;justify-content:space-between;gap:8px;font-size:0.8rem;">
              <strong style="color:#fff;">${escapeHtml(def.title)}</strong>
              <span class="tabular" style="color:var(--gold);">+${formatNumber(def.xp)} XP</span>
            </div>
            <div class="home-progress-track"><div class="home-progress-fill" style="width:${pct}%;"></div></div>
          </div>
        `;
      }).join("")}
      <button type="button" class="btn-ghost" id="homeOpenChallengesBtn" style="margin-top:auto;">All 96 Challenges</button>
    `;
    document.getElementById("homeOpenChallengesBtn")?.addEventListener("click", () => setActiveView("challenges"));
  }

  const accHost = document.getElementById("homeAccountBar");
  if (accHost) {
    const navModBtn = document.getElementById("navAdminModBtn");
  const isAdminAcc = Boolean(state.currentAccount && state.sessionToken && state.currentAccount.is_admin);
  navModBtn?.classList.toggle("hidden", !isAdminAcc);

  if (state.currentAccount && state.sessionToken) {
      const pid = getActiveOwnedPlayerId();
      const owned = state.rawPlayers.find((p) => p.player_id === pid);
      const name = owned?.gamertag || state.currentAccount.profile_name || state.currentAccount.username;
      const devCount = (state.currentAccount.linked_devices || []).length;
      accHost.innerHTML = `
        <div style="display:flex;align-items:center;gap:12px;">
          ${renderCustomEmblemSvg(owned?.emblem_data || { fg: 0, bg: 1, toggle: 1, c1: 6, c2: 0, c3: 3 }, 38)}
          <div>
            <div style="font-weight:700;color:#fff;">Signed in as ${escapeHtml(name)} <span class="key-badge" style="margin-left:6px;">${owned?.ed25519_pubkey ? "ED25519" : "ACTIVE"}</span></div>
            <div style="font-size:0.78rem;color:var(--text-dim);">${devCount} linked PC${devCount === 1 ? "" : "s"} &bull; <span class="tabular" style="color:var(--gold);">${formatNumber(state.locker?.wallet?.credits_balance || 0)} cR</span></div>
          </div>
        </div>
        <div style="display:flex;gap:8px;flex-wrap:wrap;">
          ${owned ? `<button type="button" class="btn-ghost" id="homeMyRecordBtn">My Service Record</button>` : ""}
          <button type="button" class="btn-ghost" id="homeCloudBtn">Cloud Saves &amp; PCs</button>
          <button type="button" class="btn-connect" id="homeOpenCommsBtn">Open Live Comms</button>
        </div>
      `;
      document.getElementById("homeMyRecordBtn")?.addEventListener("click", () => { if (owned) openServiceRecord(owned); });
      document.getElementById("homeCloudBtn")?.addEventListener("click", () => setActiveView("cloud"));
      document.getElementById("homeOpenCommsBtn")?.addEventListener("click", () => toggleCommsDrawer(true));
    } else {
      accHost.innerHTML = `
        <div>
          <div style="font-weight:700;color:#fff;">Link Your FaberOnline PC</div>
          <div style="font-size:0.8rem;color:var(--text-dim);">Sign in or pair a 6-digit hardware code to roam cosmetics, Cloud Saves, Fireteams &amp; private Service Records.</div>
        </div>
        <div style="display:flex;gap:8px;flex-wrap:wrap;">
          <button type="button" class="btn-connect" id="homeSignInBtn">Sign In / Link PC</button>
          <button type="button" class="btn-ghost" id="homeOpenCommsBtn">Open Live Comms</button>
        </div>
      `;
      document.getElementById("homeSignInBtn")?.addEventListener("click", openPairModal);
      document.getElementById("homeOpenCommsBtn")?.addEventListener("click", () => toggleCommsDrawer(true));
    }
  }
}

function renderComparePanel() {
  const panel = document.getElementById("srComparePanel");
  const btn = document.getElementById("srCompareBtn");
  const sel = document.getElementById("srCompareSelect");
  const body = document.getElementById("srCompareBars");
  const p = state.activePlayer;
  if (!panel || !p) return;

  if (btn) btn.textContent = state.compareOpen ? "Hide Compare" : "Compare Spartan";
  panel.classList.toggle("hidden", !state.compareOpen);
  if (!state.compareOpen) return;

  const opponents = state.rawPlayers.filter((x) => x.player_id !== p.player_id);
  if (!opponents.length) {
    if (body) body.innerHTML = `<div style="color:var(--text-dim);font-size:0.84rem;">No other Spartans loaded yet to compare against.</div>`;
    return;
  }
  if (!opponents.some((o) => o.player_id === state.compareTargetId)) {
    state.compareTargetId = opponents[0].player_id;
  }
  if (sel) {
    sel.innerHTML = opponents.map((o) =>
      `<option value="${escapeHtml(o.player_id)}" ${o.player_id === state.compareTargetId ? "selected" : ""}>${escapeHtml(o.gamertag)}</option>`
    ).join("");
  }
  const opp = opponents.find((o) => o.player_id === state.compareTargetId) || opponents[0];
  const metrics = [
    { lbl: "Career Hours", a: Number((p.total_seconds || 0) / 3600), b: Number((opp.total_seconds || 0) / 3600), fmt: (v) => `${v.toFixed(1)}h` },
    { lbl: "Matches", a: Number(p.firefight.matches + p.multiplayer.matches + p.ranked.matches), b: Number(opp.firefight.matches + opp.multiplayer.matches + opp.ranked.matches), fmt: formatNumber },
    { lbl: "Total Medals", a: Number(getTotalCampFfMedals(p) + getTotalMpMedals(p)), b: Number(getTotalCampFfMedals(opp) + getTotalMpMedals(opp)), fmt: formatNumber },
    { lbl: "FaberCE Score (G)", a: Number(p.achievement_score || 0), b: Number(opp.achievement_score || 0), fmt: (v) => `${formatNumber(v)}G` },
    { lbl: "Firefight Score", a: Number(p.firefight.score || 0), b: Number(opp.firefight.score || 0), fmt: formatNumber },
    { lbl: "Campaign Score", a: Number(p.campaign.score || 0), b: Number(opp.campaign.score || 0), fmt: formatNumber },
    { lbl: "Ranked Pts", a: Number(p.ranked.points || 0), b: Number(opp.ranked.points || 0), fmt: formatNumber }
  ];
  if (body) {
    body.innerHTML = `
      <div style="display:flex;justify-content:space-between;margin-bottom:10px;font-size:0.84rem;font-weight:700;">
        <span style="color:var(--cyan-bright);">${escapeHtml(p.gamertag)}</span>
        <span style="color:var(--text-muted);">VS</span>
        <span style="color:var(--gold);">${escapeHtml(opp.gamertag)}</span>
      </div>
      ${metrics.map((m) => {
        const mx = Math.max(m.a, m.b, 1);
        const pa = Math.round((m.a / mx) * 100);
        const pb = Math.round((m.b / mx) * 100);
        return `
          <div class="compare-row">
            <div class="compare-val-a tabular">${m.fmt(m.a)}</div>
            <div class="compare-bar-track left"><div class="compare-bar-a" style="width:${pa}%;"></div></div>
            <div class="compare-lbl">${m.lbl}</div>
            <div class="compare-bar-track"><div class="compare-bar-b" style="width:${pb}%;"></div></div>
            <div class="compare-val-b tabular">${m.fmt(m.b)}</div>
          </div>
        `;
      }).join("")}
    `;
  }
}

async function fetchFireteamParty() {
  const pid = getActiveOwnedPlayerId();
  if (!pid) {
    state.fireteamParty = null;
    renderFireteamPanel();
    if (state.commsDrawerOpen) renderCommsDrawer();
    return;
  }
  try {
    const res = await fetch(`/api/party?player_id=${encodeURIComponent(pid)}&t=${Date.now()}`, {
      cache: "no-store",
      headers: authHeaders()
    });
    if (!res.ok) return;
    const data = await res.json();
    if (data && data.ok) {
      state.fireteamParty = data.party || null;
      renderFireteamPanel();
      if (state.commsDrawerOpen) renderCommsDrawer();
    }
  } catch (_) {}
}

async function handlePartyAction(action, extra = {}) {
  const pid = getActiveOwnedPlayerId();
  if (!pid || !state.sessionToken) {
    showToast("Sign in and link a PC to manage a Fireteam.", true);
    openPairModal();
    return;
  }
  const owned = state.rawPlayers.find((p) => p.player_id === pid);
  try {
    const res = await fetch("/api/party", {
      method: "POST",
      headers: authHeaders({ "Content-Type": "application/json" }),
      body: JSON.stringify({
        action,
        player_id: pid,
        gamertag: owned?.gamertag || state.currentAccount?.profile_name || state.currentAccount?.username || "Spartan",
        nameplate: Number(owned?.nameplate_id || 0),
        emblem_fg: Number(owned?.emblem_data?.fg || 0),
        emblem_bg: Number(owned?.emblem_data?.bg || 0),
        ...extra
      })
    });
    const data = await res.json();
    if (!res.ok || !data.ok) throw new Error(data.error || "Fireteam request failed");
    state.fireteamParty = data.party || null;
    renderFireteamPanel();
    if (state.commsDrawerOpen) renderCommsDrawer();
    showToast("Fireteam updated.");
  } catch (err) {
    showToast(err.message, true);
  }
}

function renderFireteamPanel() {
  const body = document.getElementById("fireteamPartyBody");
  if (!body) return;
  const party = state.fireteamParty;
  const pid = getActiveOwnedPlayerId();

  if (!state.sessionToken || !pid) {
    body.innerHTML = `<div class="fireteam-actions"><span style="font-size:0.84rem;color:var(--text-dim);">Sign in with your linked FaberOnline account to create or join a live Fireteam party.</span><button type="button" class="btn-connect" id="ftSignInBtn">Sign In / Link PC</button></div>`;
    document.getElementById("ftSignInBtn")?.addEventListener("click", openPairModal);
    return;
  }

  if (!party || !Array.isArray(party.members) || !party.members.length) {
    body.innerHTML = `
      <div class="fireteam-actions">
        <span style="font-size:0.84rem;color:var(--text-dim);">You are not in an active Fireteam right now. Start one to coordinate ready status and launch together.</span>
        <div style="display:flex;gap:8px;flex-wrap:wrap;align-items:center;">
          <select id="ftCreateEd" class="inline-select">
            <option value="faberce">FaberCE</option>
            <option value="openforge">OpenForge (Co-Build)</option>
            <option value="spv3">SPV3</option>
            <option value="stubbs">Stubbs</option>
          </select>
          <button type="button" class="btn-connect" id="ftCreateBtn">Create Fireteam</button>
        </div>
      </div>
    `;
    document.getElementById("ftCreateBtn")?.addEventListener("click", () => {
      const ed = document.getElementById("ftCreateEd")?.value || "faberce";
      handlePartyAction("create", { target_edition: ed });
    });
    return;
  }

  const me = party.members.find((m) => String(m.player_id || "").toUpperCase() === pid);
  const readyCount = party.members.filter((m) => Number(m.ready || 0)).length;
  const reqPacks = Array.isArray(party.required_packs) ? party.required_packs : [];
  const openSlots = Math.max(0, Math.min(4, 4 - party.members.length));

  body.innerHTML = `
    <div class="fireteam-actions">
      <div style="display:flex;align-items:center;gap:8px;flex-wrap:wrap;">
        <span class="panel-tag">${escapeHtml(String(party.target_edition || "faberce").toUpperCase())}</span>
        <span class="nav-badge">${readyCount}/${party.members.length} READY</span>
        ${reqPacks.length ? `<span class="nav-badge gold">!FP: ${reqPacks.length} PACK${reqPacks.length === 1 ? "" : "S"}</span>` : `<span class="panel-tag">STOCK MAPS</span>`}
      </div>
      <div style="display:flex;gap:8px;flex-wrap:wrap;">
        <button type="button" class="btn-ghost" id="ftToggleReadyBtn">${me && me.ready ? "Unready" : "Mark Ready"}</button>
        <button type="button" class="btn-danger" id="ftLeaveBtn">Leave Party</button>
      </div>
    </div>
    <div class="fireteam-slots">
      ${party.members.map((m) => {
        const isLeader = String(m.player_id || "").toUpperCase() === String(party.leader_player_id || "").toUpperCase();
        return `
          <div class="fireteam-slot">
            ${renderCustomEmblemSvg({ fg: m.emblem_fg || 0, bg: m.emblem_bg || 0, toggle: 1, c1: 6, c2: 0, c3: 3 }, 28)}
            <div style="min-width:0;flex:1;">
              <div style="font-weight:700;font-size:0.84rem;color:#fff;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;">${escapeHtml(m.gamertag || m.player_id)}</div>
              <div style="font-size:0.7rem;color:${isLeader ? "var(--gold)" : (m.ready ? "var(--emerald)" : "var(--text-muted)")};">${isLeader ? "HOST" : (m.ready ? "READY" : "NOT READY")}</div>
            </div>
          </div>
        `;
      }).join("")}
      ${Array.from({ length: openSlots }).map(() => `<div class="fireteam-slot empty">Open Slot</div>`).join("")}
    </div>
  `;
  document.getElementById("ftToggleReadyBtn")?.addEventListener("click", () => {
    handlePartyAction("ready", { ready: !(me && me.ready) });
  });
  document.getElementById("ftLeaveBtn")?.addEventListener("click", () => handlePartyAction("leave"));
}

async function fetchCloudSaves() {
  if (!state.sessionToken) {
    state.cloudSaves = [];
    state.cloudSavesLoaded = false;
    state.cloudSavesError = "";
    if (state.view === "cloud") renderCloudView();
    return;
  }
  try {
    const res = await fetch(`/api/saves?action=manifest&t=${Date.now()}`, {
      cache: "no-store",
      headers: authHeaders()
    });
    const data = await res.json();
    if (!res.ok || !data.ok) throw new Error(data.error || "Unable to fetch cloud saves.");
    state.cloudSaves = Array.isArray(data.scopes) ? data.scopes : [];
    state.cloudSavesLoaded = true;
    state.cloudSavesError = "";
  } catch (err) {
    state.cloudSavesError = err.message || "Cloud saves unavailable.";
  }
  if (state.view === "cloud") renderCloudView();
}

async function fetchLiteManifest() {
  try {
    const res = await fetch(`/api/lite-manifest?t=${Date.now()}`, { cache: "no-store" });
    if (!res.ok) return;
    const data = await res.json();
    if (data && data.ok) {
      state.liteManifest = data;
      const box = document.getElementById("railDownloadBox");
      if (box && data.hub_version) {
        const href = String(data.hub_zip_url || "https://github.com/SutlabSol/FaberSuite/releases");
        const safeHref = href.startsWith("https://") ? href : "https://github.com/SutlabSol/FaberSuite/releases";
        box.innerHTML = `
          <div class="rail-dl-title">FaberOnline v${escapeHtml(data.hub_version)}</div>
          <div class="rail-dl-sub">Lite DLL v${escapeHtml(data.lite_dll_version || data.hub_version)}</div>
          <a href="${escapeHtml(safeHref)}" target="_blank" rel="noopener" class="btn-connect rail-dl-btn">Download Hub</a>
        `;
      }
      if (state.view === "cloud") renderCloudView();
    }
  } catch (_) {}
}

function renderCloudView() {
  const statusEl = document.getElementById("cloudSavesStatus");
  const listEl = document.getElementById("cloudSavesList");
  const devEl = document.getElementById("cloudDevicesList");
  const relEl = document.getElementById("cloudReleasesBox");

  if (statusEl && listEl) {
    if (!state.sessionToken) {
      statusEl.textContent = "SIGN IN REQUIRED";
      listEl.innerHTML = `<div style="font-size:0.84rem;color:var(--text-dim);">Sign in with your FaberOnline account to inspect synced Cloud Save archives across <code>suite</code>, <code>faberce</code>, <code>openforge</code>, and <code>stubbs</code>.</div>`;
    } else if (state.cloudSavesError) {
      statusEl.textContent = "ERROR";
      listEl.innerHTML = `<div style="font-size:0.84rem;color:var(--rose);">${escapeHtml(state.cloudSavesError)}</div>`;
    } else if (!state.cloudSaves.length) {
      statusEl.textContent = "0 ARCHIVES";
      listEl.innerHTML = `<div style="font-size:0.84rem;color:var(--text-dim);">No Cloud Save archives uploaded yet. Launch <strong>FaberOnline</strong> to sync your profiles automatically.</div>`;
    } else {
      statusEl.textContent = `${state.cloudSaves.length} SYNCED`;
      listEl.innerHTML = `<div style="display:flex;flex-direction:column;gap:10px;">${state.cloudSaves.map((sv) => `
        <div class="cloud-save-card">
          <div>
            <div style="font-weight:700;color:#fff;text-transform:uppercase;">${escapeHtml(sv.scope)} <span class="panel-tag" style="margin-left:6px;">REV ${Number(sv.revision || 1)}</span></div>
            <div class="tabular" style="font-size:0.74rem;color:var(--text-dim);margin-top:3px;">
              ${Number(sv.chunk_count || 0)} chunk(s) &bull; ${formatPackBytes(sv.comp_size || 0)} compressed (${formatPackBytes(sv.raw_size || 0)} raw) &bull; ${escapeHtml(String(sv.sha256 || "").slice(0, 12))}...
            </div>
          </div>
          <div style="text-align:right;font-size:0.74rem;color:var(--text-muted);">
            <div>${escapeHtml(sv.device_id || "Synced")}</div>
            <div>${formatAgeSec(sv.updated_at)}</div>
          </div>
        </div>
      `).join("")}</div>`;
    }
  }

  if (devEl) {
    const devs = state.currentAccount?.linked_devices || [];
    if (!state.sessionToken) {
      devEl.innerHTML = `<div style="font-size:0.84rem;color:var(--text-dim);">Sign in or enter a 6-digit hardware code to view linked Ed25519 PCs.</div>`;
    } else if (!devs.length) {
      devEl.innerHTML = `<div style="font-size:0.84rem;color:var(--text-dim);">No devices linked yet. Generate a 6-digit code in <strong>FaberOnline</strong> and link it here.</div>`;
    } else {
      devEl.innerHTML = `<div style="display:flex;flex-direction:column;gap:9px;">${devs.map((d) => `
        <div class="sub-card" style="display:flex;justify-content:space-between;align-items:center;gap:8px;">
          <div>
            <strong>${escapeHtml(d.device_id)}</strong>
            <div style="font-size:0.74rem;color:var(--text-dim);">${escapeHtml(d.device_label || "FaberOnline PC")}</div>
          </div>
          <span class="key-badge">LINKED</span>
        </div>
      `).join("")}</div>`;
    }
  }

  if (relEl) {
    const m = state.liteManifest;
    if (!m) {
      relEl.innerHTML = `<div style="font-size:0.84rem;color:var(--text-dim);">Loading latest release manifest...</div>`;
    } else {
      const hubUrl = String(m.hub_zip_url || "").startsWith("https://") ? m.hub_zip_url : "https://github.com/SutlabSol/FaberSuite/releases";
      const dllUrl = String(m.lite_dll_url || "").startsWith("https://") ? m.lite_dll_url : "https://github.com/SutlabSol/FaberSuite/releases";
      relEl.innerHTML = `
        <div class="release-grid">
          <div class="release-card">
            <div style="display:flex;justify-content:space-between;align-items:center;">
              <strong style="color:#fff;">FaberOnline Hub</strong>
              <span class="panel-tag">v${escapeHtml(m.hub_version || "5.20.1")}</span>
            </div>
            <div class="tabular" style="font-size:0.72rem;color:var(--text-muted);word-break:break-all;">SHA-256: ${escapeHtml(String(m.hub_zip_sha256 || "").slice(0, 24))}...</div>
            <a href="${escapeHtml(hubUrl)}" target="_blank" rel="noopener" class="btn-connect" style="text-decoration:none;justify-content:center;margin-top:4px;">Download ZIP</a>
          </div>
          <div class="release-card">
            <div style="display:flex;justify-content:space-between;align-items:center;">
              <strong style="color:#fff;">FaberOnlineLite.dll</strong>
              <span class="panel-tag">v${escapeHtml(m.lite_dll_version || "5.20.1")}</span>
            </div>
            <div class="tabular" style="font-size:0.72rem;color:var(--text-muted);word-break:break-all;">SHA-256: ${escapeHtml(String(m.lite_dll_sha256 || "").slice(0, 24))}...</div>
            <a href="${escapeHtml(dllUrl)}" target="_blank" rel="noopener" class="btn-ghost" style="text-decoration:none;justify-content:center;margin-top:4px;">Download DLL</a>
          </div>
        </div>
      `;
    }
  }
}

function toggleCommsDrawer(forceOpen) {
  state.commsDrawerOpen = typeof forceOpen === "boolean" ? forceOpen : !state.commsDrawerOpen;
  document.getElementById("liveCommsDrawer")?.classList.toggle("hidden", !state.commsDrawerOpen);
  if (state.commsDrawerOpen) {
    renderCommsDrawer();
    pollSocialHub();
    fetchFireteamParty();
  }
}

function renderCommsDrawer() {
  const ftEl = document.getElementById("drawerPartyMini");
  const onEl = document.getElementById("drawerOnlineMini");
  const chatEl = document.getElementById("drawerChatBox");
  const sel = document.getElementById("drawerChatRoomSelect");
  if (sel && sel.value !== state.commsRoom && Array.from(sel.options).some((o) => o.value === state.commsRoom)) {
    sel.value = state.commsRoom;
  }

  if (ftEl) {
    const party = state.fireteamParty;
    if (party && Array.isArray(party.members) && party.members.length) {
      ftEl.innerHTML = `<div style="display:flex;flex-direction:column;gap:5px;">${party.members.map((m) =>
        `<div class="drawer-online-row"><span class="dot-live on"></span><strong>${escapeHtml(m.gamertag || m.player_id)}</strong><span style="margin-left:auto;font-size:0.68rem;color:${m.ready ? "var(--emerald)" : "var(--text-muted)"};">${m.ready ? "RDY" : "..."}</span></div>`
      ).join("")}</div>`;
    } else {
      ftEl.innerHTML = `<div style="font-size:0.76rem;color:var(--text-muted);">No active Fireteam. <button type="button" class="inline-link-btn" id="drawerJumpLobbies">Open Lobbies</button></div>`;
      document.getElementById("drawerJumpLobbies")?.addEventListener("click", () => setActiveView("lobbies"));
    }
  }

  if (onEl) {
    const list = state.socialData.online_players || [];
    onEl.innerHTML = list.length
      ? list.slice(0, 8).map((o) => `
          <div class="drawer-online-row">
            <span class="dot-live ${presenceDotClass({ ...o, online: true }) || "on"}"></span>
            <span style="font-weight:600;color:#fff;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;">${escapeHtml(o.gamertag || o.player_id)}</span>
            ${formatGameBadge(o.active_game)}
          </div>
        `).join("")
      : `<div style="font-size:0.76rem;color:var(--text-muted);">No Spartans online right now.</div>`;
  }

  if (chatEl) {
    const msgs = state.socialData.chat_messages || [];
    chatEl.innerHTML = msgs.length
      ? msgs.slice(-30).map((m) => `<div class="chat-line" style="font-size:0.76rem;padding:5px 8px;"><strong>${escapeHtml(m.gamertag || m.sender_id || "Spartan")}</strong>: ${escapeHtml(m.body || "")}</div>`).join("")
      : `<div style="font-size:0.76rem;color:var(--text-muted);">No messages in #${escapeHtml(state.commsRoom || "global")} yet.</div>`;
    chatEl.scrollTop = chatEl.scrollHeight;
  }
}

function getCmdPaletteItems(query) {
  const q = String(query || "").trim().toLowerCase();
  const views = [
    { kind: "PAGE", title: "Home / Command", sub: "Live KPIs, featured lobbies & daily pulse", run: () => setActiveView("home") },
    { kind: "PAGE", title: "Leaderboards & Directory", sub: "FaberCE, SPV3 & Stubbs standings", run: () => setActiveView("directory") },
    { kind: "PAGE", title: "Lobbies & Fireteam Party", sub: "Live joinable games, OpenForge co-build & LFG", run: () => setActiveView("lobbies") },
    { kind: "PAGE", title: "Spartan Locker", sub: "161 Season cosmetics, visors, FX & skins", run: () => setActiveView("locker") },
    { kind: "PAGE", title: "Challenges", sub: "96-challenge daily & weekly rotation", run: () => setActiveView("challenges") },
    { kind: "PAGE", title: "Events", sub: "Limited-time seasonal events & nameplates", run: () => setActiveView("events") },
    { kind: "PAGE", title: "File Share", sub: "F10 screenshot gallery", run: () => setActiveView("fileshare") },
    { kind: "PAGE", title: "SharedForge Workshop", sub: "OpenForge .ofpack asset packs & overlay themes", run: () => setActiveView("packs") },
    { kind: "PAGE", title: "Comms", sub: "Friends roster & multi-room chat", run: () => setActiveView("comms") },
    { kind: "PAGE", title: "Cloud Saves & Devices", sub: "Cross-PC saves, Ed25519 PCs & downloads", run: () => setActiveView("cloud") },
    { kind: "PAGE", title: "How It Works", sub: "Privacy, Ed25519 keys & reset epochs", run: () => setActiveView("philosophy") }
  ];
  const spItems = state.rawPlayers.slice(0, 40).map((p) => ({
    kind: "SPARTAN",
    title: p.gamertag,
    sub: `${p.mcc_rank_name || "Spartan"} • ${formatNumber(getSuiteGamerscore(p))}G`,
    run: () => openServiceRecord(p)
  }));
  const lbItems = state.liveLobbies.slice(0, 20).map((l) => ({
    kind: "LOBBY",
    title: l.title || "Live Lobby",
    sub: `${String(l.edition || "faberce").toUpperCase()} • ${l.map_name || ""} (${l.players || 1}/${l.max_players || 16})`,
    run: () => setActiveView("lobbies")
  }));
  const pkItems = (state.assetPacksData?.packs || []).slice(0, 15).map((pk) => ({
    kind: "PACK",
    title: pk.title || pk.pack_id,
    sub: `SharedForge .ofpack v${pk.version || "1.0.0"}`,
    run: () => { state.workshopSub = "packs"; setActiveView("packs"); }
  }));

  const all = [...views, ...spItems, ...lbItems, ...pkItems];
  return all.filter((it) => !q || `${it.kind} ${it.title} ${it.sub}`.toLowerCase().includes(q)).slice(0, 12);
}

function renderCmdPaletteResults() {
  const host = document.getElementById("cmdPaletteResults");
  if (!host) return;
  const items = getCmdPaletteItems(state.cmdQuery);
  if (state.cmdSelectedIdx >= items.length) state.cmdSelectedIdx = 0;
  host.innerHTML = items.length
    ? items.map((it, i) => `
        <button type="button" class="cmd-item ${i === state.cmdSelectedIdx ? "active" : ""}" data-cmdidx="${i}">
          <div>
            <div class="cmd-item-title">${escapeHtml(it.title)}</div>
            <div class="cmd-item-sub">${escapeHtml(it.sub)}</div>
          </div>
          <span class="panel-tag">${it.kind}</span>
        </button>
      `).join("")
    : `<div style="padding:18px;text-align:center;color:var(--text-muted);font-size:0.84rem;">No matches found.</div>`;

  host.querySelectorAll("[data-cmdidx]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const idx = Number(btn.getAttribute("data-cmdidx") || 0);
      const item = items[idx];
      if (item) activateCmdItem(item);
    });
  });
}

function activateCmdItem(item) {
  closeCmdPalette();
  if (item && typeof item.run === "function") item.run();
}

function openCmdPalette() {
  state.cmdPaletteOpen = true;
  state.cmdQuery = "";
  state.cmdSelectedIdx = 0;
  document.getElementById("cmdPaletteBackdrop")?.classList.remove("hidden");
  const inp = document.getElementById("cmdPaletteInput");
  if (inp) { inp.value = ""; inp.focus(); }
  renderCmdPaletteResults();
}

function closeCmdPalette() {
  state.cmdPaletteOpen = false;
  document.getElementById("cmdPaletteBackdrop")?.classList.add("hidden");
}

async function initHaloStats() {
  loadLocalPersistence();
  loadHalo3EmblemAtlases();
  bindEvents();
  updateHeaderAuthUi();
  const hash = window.location.hash || "";
  if (hash === "#packs?sub=themes") {
    state.workshopSub = "themes";
    setActiveView("packs");
  } else {
    const allowed = ["home", "directory", "lobbies", "locker", "challenges", "events", "fileshare", "packs", "comms", "cloud", "philosophy", "moderation"];
    const hKey = hash.replace(/^#/, "");
    setActiveView(allowed.includes(hKey) ? hKey : "home");
  }
  renderHomeView();
  renderDirectory();
  updateChallengeCountdowns();
  await Promise.all([
    fetchLiveStats(),
    fetchLiveEvents(),
    fetchAssetPacks(),
    fetchOverlayThemes(),
    fetchLiveLobbies(),
    fetchFileshare(),
    fetchLiteManifest(),
    pollSocialHub()
  ]);
  if (state.sessionToken) {
    fetchFireteamParty();
    fetchCloudSaves();
  }
  renderHomeView();
  if (state.view === "locker") await loadLockerView(true);
  setInterval(updateChallengeCountdowns, 1000);
  setInterval(pollSocialHub, 10000);
  setInterval(fetchLiveLobbies, 15000);
  setInterval(fetchLiveStats, 25000);
}

document.addEventListener("DOMContentLoaded", () => {
  document.addEventListener("click", (ev) => {
    const subBtn = ev.target.closest("[data-pack-sub]");
    if (subBtn) {
      togglePackSubscription(subBtn.getAttribute("data-pack-sub"), subBtn.getAttribute("data-pack-sub-val") === "true");
      return;
    }
    const prBtn = ev.target.closest("[data-pack-review]");
    if (prBtn) {
      reviewPendingPack(prBtn.getAttribute("data-pack-review"), prBtn.getAttribute("data-pack-decision"));
      return;
    }
    const trBtn = ev.target.closest("[data-theme-review]");
    if (trBtn) {
      reviewPendingTheme(trBtn.getAttribute("data-theme-review"), trBtn.getAttribute("data-theme-decision"));
    }
  });
  initHaloStats();
});

/* --- FaberOnline v5.6.0: Direct Messages, 15s Voice Playback, Motto & Blocks --- */
(function initFaberMessagesDrawer() {
  let activeAudioUrl = null;
  function getToken() {
    return (typeof state !== "undefined" && (state.sessionToken || state.authToken)) || localStorage.getItem("hs_session_token") || "";
  }
  function getPlayerId() {
    if (typeof getActiveOwnedPlayerId === "function") {
      const p = getActiveOwnedPlayerId();
      if (p) return p;
    }
    if (typeof state !== "undefined" && state.currentUser && state.currentUser.primary_device_id) {
      return state.currentUser.primary_device_id;
    }
    return "";
  }
  function esc(s) {
    return String(s || "").replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", "\"": "&quot;", "'": "&#39;" }[c]));
  }
  async function refreshInbox() {
    const listEl = document.getElementById("drawerMsgList");
    const blkEl = document.getElementById("drawerBlockList");
    if (!listEl) return;
    const tok = getToken();
    if (!tok) {
      listEl.innerHTML = `<div style="font-size:0.75rem;color:var(--text-dim);">Sign in to view direct &amp; voice messages.</div>`;
      if (blkEl) blkEl.innerHTML = "";
      return;
    }
    try {
      const pid = getPlayerId();
      const q = pid ? `?player_id=${encodeURIComponent(pid)}` : "";
      const res = await fetch(`/api/messages${q}`, { headers: { Authorization: `Bearer ${tok}` } });
      const data = await res.json();
      if (!data || !data.ok) {
        listEl.innerHTML = `<div style="font-size:0.75rem;color:var(--text-dim);">Unable to load inbox.</div>`;
        return;
      }
      const rows = data.inbox || [];
      if (!rows.length) {
        listEl.innerHTML = `<div style="font-size:0.75rem;color:var(--text-dim);">No direct messages yet.</div>`;
      } else {
        listEl.innerHTML = rows.map((m) => {
          const isVoice = m.kind === "voice";
          const secs = Math.max(1, Math.round(Number(m.duration_ms || 0) / 1000));
          const dot = m.read_at ? "" : `<span style="color:#34d399;margin-right:4px;">&bull;</span>`;
          const playBtn = isVoice
            ? `<button type="button" class="btn-ghost" data-play-msg="${m.id}" style="padding:2px 6px;font-size:0.68rem;">Play ${secs}s</button>`
            : "";
          return `<div style="padding:5px 6px;border-bottom:1px solid rgba(255,255,255,0.08);font-size:0.75rem;">
            <div style="display:flex;justify-content:space-between;align-items:center;gap:6px;">
              <strong>${dot}${esc(m.from_name)}</strong>
              <span style="display:flex;gap:4px;">${playBtn}<button type="button" class="safety-pill" data-blk-msg-pid="${esc(m.from_id)}" data-blk-msg-name="${esc(m.from_name)}">Blk</button><button type="button" class="safety-pill" data-rpt-msg-id="${m.id}" data-rpt-msg-pid="${esc(m.from_id)}" data-rpt-msg-name="${esc(m.from_name)}" data-rpt-msg-surf="${isVoice ? "voice" : "dm"}" data-rpt-msg-snip="${esc(String(m.body || "").slice(0, 180))}">Rpt</button><button type="button" class="btn-ghost" data-del-msg="${m.id}" style="padding:2px 5px;font-size:0.66rem;">&times;</button></span>
            </div>
            <div style="color:var(--text-dim);margin-top:2px;">${isVoice ? `[VOICE ${secs}s] ` : ""}${esc(m.body)}</div>
          </div>`;
        }).join("");
      }
      if (blkEl) {
        const blks = data.blocks || [];
        blkEl.innerHTML = blks.length
          ? `<div style="margin-bottom:4px;font-weight:600;color:var(--text-dim);">Safety List (${blks.length}):</div>` + blks.map((b) => {
              const mv = Number(b.blocked ? 1 : (b.mute_voice ?? 1)) ? 1 : 0;
              const mc = Number(b.blocked ? 1 : (b.mute_chat ?? 0)) ? 1 : 0;
              const bl = Number(b.blocked ? 1 : 0) ? 1 : 0;
              return `<div style="display:flex;justify-content:space-between;align-items:center;gap:6px;padding:3px 0;border-bottom:1px solid rgba(255,255,255,0.06);">
                <span style="overflow:hidden;text-overflow:ellipsis;white-space:nowrap;">${esc(b.target_name)}</span>
                <span style="display:flex;gap:3px;flex-shrink:0;">
                  <button type="button" class="safety-pill ${mv ? "on-voice" : ""}" data-saf-tog="voice" data-tid="${esc(b.target_id)}" data-tname="${esc(b.target_name)}" data-mv="${mv}" data-mc="${mc}" data-bl="${bl}">V</button>
                  <button type="button" class="safety-pill ${mc ? "on-chat" : ""}" data-saf-tog="chat" data-tid="${esc(b.target_id)}" data-tname="${esc(b.target_name)}" data-mv="${mv}" data-mc="${mc}" data-bl="${bl}">C</button>
                  <button type="button" class="safety-pill ${bl ? "on-block" : ""}" data-saf-tog="block" data-tid="${esc(b.target_id)}" data-tname="${esc(b.target_name)}" data-mv="${mv}" data-mc="${mc}" data-bl="${bl}">${bl ? "CLR" : "BLK"}</button>
                </span>
              </div>`;
            }).join("")
          : "";
      }
    } catch (_) {}
  }
  async function playVoiceMsg(msgId) {
    const host = document.getElementById("drawerAudioHost");
    const tok = getToken();
    if (!host || !tok) return;
    try {
      const pid = getPlayerId();
      const q = `action=audio&msg_id=${encodeURIComponent(msgId)}${pid ? `&player_id=${encodeURIComponent(pid)}` : ""}`;
      const res = await fetch(`/api/messages?${q}`, { headers: { Authorization: `Bearer ${tok}` } });
      if (!res.ok) return;
      const blob = await res.blob();
      if (activeAudioUrl) URL.revokeObjectURL(activeAudioUrl);
      activeAudioUrl = URL.createObjectURL(blob);
      host.innerHTML = `<audio controls autoplay style="width:100%;height:30px;" src="${activeAudioUrl}"></audio>`;
      await fetch("/api/messages", {
        method: "POST",
        headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
        body: JSON.stringify({ action: "mark_read", player_id: pid, msg_id: Number(msgId) })
      });
    } catch (_) {}
  }
  document.addEventListener("DOMContentLoaded", () => {
    const refBtn = document.getElementById("drawerMsgRefreshBtn");
    if (refBtn) refBtn.addEventListener("click", refreshInbox);
    const listEl = document.getElementById("drawerMsgList");
    if (listEl) {
      listEl.addEventListener("click", async (ev) => {
        const playBtn = ev.target.closest("[data-play-msg]");
        if (playBtn) { await playVoiceMsg(playBtn.getAttribute("data-play-msg")); return; }
        const blkBtn = ev.target.closest("[data-blk-msg-pid]");
        if (blkBtn) {
          window.setFaberSafety({ targetId: blkBtn.getAttribute("data-blk-msg-pid"), targetName: blkBtn.getAttribute("data-blk-msg-name"), muteVoice: true, muteChat: true, blocked: true });
          return;
        }
        const rptBtn = ev.target.closest("[data-rpt-msg-id]");
        if (rptBtn) {
          window.openFaberReportModal({
            targetId: rptBtn.getAttribute("data-rpt-msg-pid"),
            targetName: rptBtn.getAttribute("data-rpt-msg-name"),
            surface: rptBtn.getAttribute("data-rpt-msg-surf") || "dm",
            contextRef: rptBtn.getAttribute("data-rpt-msg-id") || "",
            snippet: rptBtn.getAttribute("data-rpt-msg-snip") || ""
          });
          return;
        }
        const delBtn = ev.target.closest("[data-del-msg]");
        if (delBtn) {
          const tok = getToken();
          if (!tok) return;
          await fetch("/api/messages", {
            method: "POST",
            headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
            body: JSON.stringify({ action: "delete", player_id: getPlayerId(), msg_id: Number(delBtn.getAttribute("data-del-msg")) })
          });
          refreshInbox();
        }
      });
    }
    const blkEl = document.getElementById("drawerBlockList");
    if (blkEl) {
      blkEl.addEventListener("click", async (ev) => {
        const tog = ev.target.closest("[data-saf-tog]");
        if (!tog) return;
        const kind = tog.getAttribute("data-saf-tog");
        const tid = tog.getAttribute("data-tid");
        const tname = tog.getAttribute("data-tname");
        const mv = tog.getAttribute("data-mv") === "1";
        const mc = tog.getAttribute("data-mc") === "1";
        const bl = tog.getAttribute("data-bl") === "1";
        if (kind === "voice") await window.setFaberSafety({ targetId: tid, targetName: tname, muteVoice: !mv, muteChat: mc, blocked: false });
        else if (kind === "chat") await window.setFaberSafety({ targetId: tid, targetName: tname, muteVoice: mv, muteChat: !mc, blocked: false });
        else if (kind === "block") {
          if (bl) await window.setFaberSafety({ targetId: tid, targetName: tname, muteVoice: false, muteChat: false, blocked: false });
          else await window.setFaberSafety({ targetId: tid, targetName: tname, muteVoice: true, muteChat: true, blocked: true });
        }
      });
    }
    const dmForm = document.getElementById("drawerDmForm");
    if (dmForm) {
      dmForm.addEventListener("submit", async (ev) => {
        ev.preventDefault();
        const tok = getToken();
        const toEl = document.getElementById("drawerDmToInput");
        const bodyEl = document.getElementById("drawerDmBodyInput");
        if (!tok || !toEl || !bodyEl || !toEl.value.trim() || !bodyEl.value.trim()) return;
        await fetch("/api/messages", {
          method: "POST",
          headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
          body: JSON.stringify({ action: "send_text", player_id: getPlayerId(), to_id: toEl.value.trim(), body: bodyEl.value.trim() })
        });
        bodyEl.value = "";
        refreshInbox();
      });
    }
    const mottoForm = document.getElementById("drawerMottoForm");
    if (mottoForm) {
      mottoForm.addEventListener("submit", async (ev) => {
        ev.preventDefault();
        const tok = getToken();
        const mEl = document.getElementById("drawerMottoInput");
        if (!tok || !mEl) return;
        await fetch("/api/social", {
          method: "POST",
          headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
          body: JSON.stringify({ action: "set_motto", player_id: getPlayerId(), motto: mEl.value.trim() })
        });
      });
    }
    setTimeout(refreshInbox, 1500);
    const openCred = document.getElementById("openCreditsModalBtn");
    const closeCred = document.getElementById("closeCreditsModalBtn");
    const credModal = document.getElementById("creditsModal");
    if (openCred && credModal) openCred.addEventListener("click", () => credModal.classList.remove("hidden"));
    if (closeCred && credModal) closeCred.addEventListener("click", () => credModal.classList.add("hidden"));
    if (credModal) credModal.addEventListener("click", (ev) => { if (ev.target === credModal) credModal.classList.add("hidden"); });

    /* Global Report Modal & Admin Moderation Queue (v5.12.0) */
    const repModal = document.getElementById("reportModal");
    const repForm = document.getElementById("reportPlayerForm");
    const repStatus = document.getElementById("reportStatusText");
    let modFilter = "pending";
    let modCache = { reports: [], active_sanctions: [], counts: { pending: 0, sanctioned: 0, dismissed: 0, active_sanctions: 0 } };

    window.setFaberSafety = async ({ targetId, targetName, muteVoice, muteChat, blocked }) => {
      const tok = getToken();
      if (!tok) { if (typeof showToast === "function") showToast("Sign in first to mute or block players.", true); if (typeof openPairModal === "function") openPairModal(); return; }
      try {
        const res = await fetch("/api/messages", {
          method: "POST",
          headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
          body: JSON.stringify({
            action: "safety_set",
            player_id: getPlayerId(),
            target_id: targetId,
            target_name: targetName || targetId,
            mute_voice: Boolean(muteVoice),
            mute_chat: Boolean(muteChat),
            blocked: Boolean(blocked)
          })
        });
        const data = await res.json();
        if (!res.ok || !data.ok) { if (typeof showToast === "function") showToast(data.error || "Safety update failed.", true); return; }
        if (typeof showToast === "function") {
          showToast(blocked ? `Blocked ${targetName || targetId}.` : ((!muteVoice && !muteChat) ? `Cleared safety entry for ${targetName || targetId}.` : `Updated mute settings for ${targetName || targetId}.`));
        }
        refreshInbox();
        if (typeof pollSocialHub === "function") pollSocialHub();
        if (typeof fetchLiveLobbies === "function") fetchLiveLobbies();
        if (typeof fetchLiveStats === "function") fetchLiveStats();
      } catch (_) {}
    };

    window.openFaberReportModal = ({ targetId, targetName, surface, contextRef, snippet }) => {
      if (!repModal || !targetId) return;
      document.getElementById("reportTargetId").value = targetId;
      document.getElementById("reportTargetName").value = targetName || targetId;
      document.getElementById("reportTargetDisplay").textContent = targetName || targetId;
      document.getElementById("reportSurface").value = surface || "chat";
      document.getElementById("reportSurfaceTag").textContent = String(surface || "chat").toUpperCase();
      document.getElementById("reportContextRef").value = contextRef || "";
      document.getElementById("reportEvidenceSnippet").value = snippet || "";
      document.getElementById("reportNotesInput").value = "";
      document.getElementById("reportAlsoBlock").checked = true;
      if (repStatus) repStatus.textContent = "";
      repModal.classList.remove("hidden");
    };

    const closeRep = () => repModal?.classList.add("hidden");
    document.getElementById("closeReportModalBtn")?.addEventListener("click", closeRep);
    document.getElementById("cancelReportModalBtn")?.addEventListener("click", closeRep);
    repModal?.addEventListener("click", (ev) => { if (ev.target === repModal) closeRep(); });

    repForm?.addEventListener("submit", async (ev) => {
      ev.preventDefault();
      const tok = getToken();
      if (!tok) { if (repStatus) repStatus.textContent = "Sign in first to submit a report."; return; }
      const targetId = document.getElementById("reportTargetId").value;
      const targetName = document.getElementById("reportTargetName").value;
      const surface = document.getElementById("reportSurface").value;
      const contextRef = document.getElementById("reportContextRef").value;
      const evidenceSnippet = document.getElementById("reportEvidenceSnippet").value;
      const category = document.getElementById("reportCategorySelect").value;
      const notes = document.getElementById("reportNotesInput").value.trim();
      const alsoBlock = document.getElementById("reportAlsoBlock").checked;
      try {
        const res = await fetch("/api/reports", {
          method: "POST",
          headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
          body: JSON.stringify({
            action: "submit",
            player_id: getPlayerId(),
            target_id: targetId,
            target_name: targetName,
            category,
            surface,
            context_ref: contextRef,
            evidence_snippet: evidenceSnippet,
            notes,
            also_block: alsoBlock
          })
        });
        const data = await res.json();
        if (!res.ok || !data.ok) { if (repStatus) repStatus.textContent = data.error || "Could not submit report."; return; }
        closeRep();
        if (typeof showToast === "function") showToast(alsoBlock ? "Report submitted for human review & player blocked." : "Report submitted for human review.");
        refreshInbox();
        if (typeof fetchLiveLobbies === "function") fetchLiveLobbies();
        if (typeof fetchLiveStats === "function") fetchLiveStats();
      } catch (_) {
        if (repStatus) repStatus.textContent = "Network error submitting report.";
      }
    });

    function renderModQueue() {
      const bodyEl = document.getElementById("modQueueBody");
      const badge = document.getElementById("modNavBadge");
      const c = modCache.counts || {};
      const setTxt = (id, v) => { const el = document.getElementById(id); if (el) el.textContent = String(v || 0); };
      setTxt("modCntPending", c.pending);
      setTxt("modCntSanctioned", c.sanctioned);
      setTxt("modCntDismissed", c.dismissed);
      setTxt("modCntActive", c.active_sanctions);
      if (badge) badge.textContent = String(c.pending || 0);
      if (!bodyEl) return;

      if (modFilter === "sanctions") {
        const list = modCache.active_sanctions || [];
        bodyEl.innerHTML = list.length ? list.map((s) => `
          <div class="mod-card">
            <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap;">
              <div><strong>${esc(s.target_name || s.target_id)}</strong> <span class="panel-tag">${esc(s.action_type)}</span></div>
              <button type="button" class="btn-ghost" data-lift-sanction="${esc(s.action_id)}">Lift Sanction</button>
            </div>
            <div style="font-size:0.78rem;color:var(--text-dim);">Reason: ${esc(s.reason || "")} &bull; Expires: ${s.expires_at ? new Date(s.expires_at * 1000).toISOString() : "Permanent"}</div>
          </div>
        `).join("") : `<div style="font-size:0.82rem;color:var(--text-muted);">No active sanctions.</div>`;
        return;
      }

      const rows = (modCache.reports || []).filter((r) => r.status === modFilter);
      bodyEl.innerHTML = rows.length ? rows.map((r) => `
        <div class="mod-card" data-rpt-card="${esc(r.report_id)}">
          <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap;">
            <div>
              <strong>${esc(r.target_name || r.target_id)}</strong>
              <span class="panel-tag">${esc(r.category)}</span>
              <span class="panel-tag">${esc(r.surface)}</span>
              ${Number(r.repeat_count_30d || 0) > 1 ? `<span class="nav-badge gold">${r.repeat_count_30d}x in 30d</span>` : ""}
            </div>
            <span style="font-size:0.74rem;color:var(--text-muted);">By ${esc(r.reporter_name || r.reporter_id)} &bull; ${new Date((r.created_at || 0) * 1000).toISOString().slice(0, 16).replace("T", " ")} UTC</span>
          </div>
          ${r.evidence && r.evidence.snippet ? `<div class="mod-evidence">${esc(r.evidence.snippet)}</div>` : ""}
          ${r.notes ? `<div style="font-size:0.8rem;color:var(--text-dim);">Notes: ${esc(r.notes)}</div>` : ""}
          ${r.status === "pending" ? `
            <div class="mod-actions">
              <select class="inline-select" data-mod-dur="${esc(r.report_id)}">
                <option value="24h">24h</option>
                <option value="1h">1h</option>
                <option value="7d">7d</option>
                <option value="30d">30d</option>
                <option value="perm">Permanent</option>
              </select>
              <input type="text" class="inline-input" data-mod-note="${esc(r.report_id)}" placeholder="Resolution note..." style="max-width:200px;" />
              <button type="button" class="btn-ghost" data-mod-act="dismiss" data-rid="${esc(r.report_id)}">Dismiss</button>
              <button type="button" class="btn-ghost" data-mod-act="warn" data-rid="${esc(r.report_id)}">Warn</button>
              <button type="button" class="safety-pill on-chat" data-mod-act="chat_mute" data-rid="${esc(r.report_id)}">Chat Mute</button>
              <button type="button" class="safety-pill on-voice" data-mod-act="voice_mute" data-rid="${esc(r.report_id)}">Voice Mute</button>
              <button type="button" class="safety-pill on-block" data-mod-act="social_suspend" data-rid="${esc(r.report_id)}">Social Suspend</button>
              <button type="button" class="btn-danger" data-mod-act="ban" data-rid="${esc(r.report_id)}">Ban</button>
            </div>
          ` : `<div style="font-size:0.78rem;color:var(--emerald);">Resolved: ${esc(r.resolution_action || r.status)} ${r.resolution_notes ? `&mdash; ${esc(r.resolution_notes)}` : ""}</div>`}
        </div>
      `).join("") : `<div style="font-size:0.82rem;color:var(--text-muted);">No reports in "${esc(modFilter)}".</div>`;
    }

    async function refreshModQueue() {
      const tok = getToken();
      if (!tok) return;
      try {
        const res = await fetch(`/api/reports?t=${Date.now()}`, { headers: { Authorization: `Bearer ${tok}` } });
        const data = await res.json();
        if (res.ok && data.ok && data.is_admin) {
          modCache = data;
          renderModQueue();
        }
      } catch (_) {}
    }

    document.getElementById("refreshModQueueBtn")?.addEventListener("click", refreshModQueue);
    document.getElementById("modFilterTabs")?.addEventListener("click", (ev) => {
      const tab = ev.target.closest("[data-modfilter]");
      if (!tab) return;
      modFilter = tab.getAttribute("data-modfilter") || "pending";
      document.querySelectorAll("#modFilterTabs [data-modfilter]").forEach((b) => b.classList.toggle("active", b === tab));
      renderModQueue();
    });
    document.getElementById("modQueueBody")?.addEventListener("click", async (ev) => {
      const tok = getToken();
      if (!tok) return;
      const lift = ev.target.closest("[data-lift-sanction]");
      if (lift) {
        await fetch("/api/reports", {
          method: "POST",
          headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
          body: JSON.stringify({ action: "lift_sanction", action_id: lift.getAttribute("data-lift-sanction") })
        });
        refreshModQueue();
        return;
      }
      const actBtn = ev.target.closest("[data-mod-act]");
      if (!actBtn) return;
      const rid = actBtn.getAttribute("data-rid");
      const resAction = actBtn.getAttribute("data-mod-act");
      const dur = document.querySelector(`[data-mod-dur="${rid}"]`)?.value || "24h";
      const note = document.querySelector(`[data-mod-note="${rid}"]`)?.value || "";
      const res = await fetch("/api/reports", {
        method: "POST",
        headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
        body: JSON.stringify({ action: "resolve", report_id: rid, resolution_action: resAction, duration: dur, resolution_notes: note })
      });
      if (res.ok) refreshModQueue();
    });

    window.FaberSafety = { refreshModQueue, refreshInbox };

    /* ============================================================
     * First-Party Bug Report Modal & Admin Bug Triage Queue (v5.16.0)
     * ============================================================ */
    let bugFilter = "open";
    let bugProdFilter = "all";
    let bugCache = { bugs: [], counts: {} };

    function openBugModal(tab = "form") {
      const m = document.getElementById("bugReportModal");
      if (!m) return;
      m.classList.remove("hidden");
      const authNote = document.getElementById("bugAuthNotice");
      const tok = getToken();
      if (authNote) authNote.classList.toggle("hidden", Boolean(tok));
      const statusEl = document.getElementById("bugSubmitStatus");
      if (statusEl) statusEl.textContent = "";
      switchBugTab(tab);
      if (tok) refreshMyBugs();
    }

    function closeBugModal() {
      document.getElementById("bugReportModal")?.classList.add("hidden");
    }

    function switchBugTab(tab) {
      document.querySelectorAll("#bugModalTabs [data-bugtab]").forEach((b) => {
        b.classList.toggle("active", b.getAttribute("data-bugtab") === tab);
      });
      document.getElementById("bugTabForm")?.classList.toggle("hidden", tab !== "form");
      document.getElementById("bugTabMine")?.classList.toggle("hidden", tab !== "mine");
    }

    async function refreshMyBugs() {
      const tok = getToken();
      const listEl = document.getElementById("myBugsList");
      const cntEl = document.getElementById("myBugsCount");
      if (!tok || !listEl) return;
      try {
        const res = await fetch(`/api/bugs?t=${Date.now()}`, { headers: { Authorization: `Bearer ${tok}` } });
        const data = await res.json();
        if (!res.ok || !data.ok) return;
        const rows = data.my_bugs || data.bugs || [];
        if (cntEl) cntEl.textContent = String(rows.length);
        listEl.innerHTML = rows.length ? rows.map((b) => `
          <div class="mod-card">
            <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap;">
              <div>
                <span class="panel-tag">${esc(b.status)}</span>
                <span class="panel-tag">${esc(b.severity)}</span>
                <span style="font-size:0.74rem;color:var(--text-muted);margin-left:4px;">${esc(b.bug_id)} &bull; ${esc(b.product)}</span>
              </div>
              <span style="font-size:0.72rem;color:var(--text-muted);">${new Date((b.created_at || 0) * 1000).toISOString().slice(0, 16).replace("T", " ")} UTC</span>
            </div>
            <div style="font-weight:700;color:#fff;margin-top:4px;">${esc(b.title)}</div>
            ${b.admin_notes ? `<div style="font-size:0.78rem;color:var(--cyan-bright);margin-top:4px;"><strong>Admin Note:</strong> ${esc(b.admin_notes)}</div>` : `<div style="font-size:0.75rem;color:var(--text-dim);margin-top:4px;">Awaiting triage review.</div>`}
          </div>
        `).join("") : `<div style="color:var(--text-muted);font-size:0.82rem;">You haven't submitted any bug reports yet.</div>`;
      } catch (_) {}
    }

    function renderBugQueue() {
      const bodyEl = document.getElementById("adminBugQueueBody");
      const c = bugCache.counts || {};
      const setTxt = (id, v) => { const el = document.getElementById(id); if (el) el.textContent = String(v || 0); };
      setTxt("bugCntOpen", c.open);
      setTxt("bugCntTriaged", c.triaged);
      setTxt("bugCntProgress", c.in_progress);
      setTxt("bugCntFixed", c.fixed);
      setTxt("bugCntWontfix", c.wontfix);
      setTxt("bugCntDuplicate", c.duplicate);
      if (!bodyEl) return;

      const rows = (bugCache.bugs || [])
        .filter((b) => b.status === bugFilter)
        .filter((b) => bugProdFilter === "all" || b.product === bugProdFilter);

      bodyEl.innerHTML = rows.length ? rows.map((b) => `
        <div class="mod-card" data-bug-card="${esc(b.bug_id)}">
          <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap;">
            <div>
              <span class="nav-badge ${b.severity === "blocker" || b.severity === "high" ? "gold" : ""}">${esc(b.severity)}</span>
              <span class="panel-tag">${esc(b.product_name || b.product)}</span>
              <span class="panel-tag">${esc(b.category)}</span>
              <span style="font-size:0.74rem;color:var(--text-muted);margin-left:4px;">${esc(b.bug_id)} &bull; ${esc(b.reporter_name || b.reporter_id)} &bull; ${esc(b.client_version || b.source)}</span>
            </div>
            <button type="button" class="btn-ghost" data-copy-bug-gh="${esc(b.bug_id)}" style="padding:3px 9px;font-size:0.72rem;">Copy GitHub Issue</button>
          </div>
          <div style="font-weight:700;color:#fff;margin-top:5px;">${esc(b.title)}</div>
          <div style="font-size:0.8rem;color:var(--text-dim);margin-top:3px;">${esc(b.description)}</div>
          ${b.repro_steps ? `<div style="font-size:0.76rem;color:var(--text-muted);margin-top:4px;"><strong>Repro:</strong> ${esc(b.repro_steps)}</div>` : ""}
          ${b.log_excerpt ? `<details style="margin-top:6px;"><summary style="cursor:pointer;font-size:0.74rem;color:var(--cyan-bright);">View Redacted Diagnostics</summary><pre class="mod-evidence" style="white-space:pre-wrap;font-size:0.7rem;max-height:180px;overflow:auto;">${esc(b.log_excerpt)}</pre></details>` : ""}
          <div class="mod-actions" style="margin-top:8px;">
            <select class="inline-select" data-bug-status="${esc(b.bug_id)}">
              <option value="open"${b.status === "open" ? " selected" : ""}>open</option>
              <option value="triaged"${b.status === "triaged" ? " selected" : ""}>triaged</option>
              <option value="in_progress"${b.status === "in_progress" ? " selected" : ""}>in_progress</option>
              <option value="fixed"${b.status === "fixed" ? " selected" : ""}>fixed</option>
              <option value="wontfix"${b.status === "wontfix" ? " selected" : ""}>wontfix</option>
              <option value="duplicate"${b.status === "duplicate" ? " selected" : ""}>duplicate</option>
            </select>
            <input type="text" class="inline-input" data-bug-note="${esc(b.bug_id)}" value="${esc(b.admin_notes || "")}" placeholder="Resolution note visible to reporter..." style="flex:1;min-width:180px;" />
            <button type="button" class="btn-connect" data-bug-save="${esc(b.bug_id)}" style="padding:5px 12px;font-size:0.74rem;">Save Update</button>
          </div>
        </div>
      `).join("") : `<div style="font-size:0.82rem;color:var(--text-muted);">No bug reports in "${esc(bugFilter)}".</div>`;
    }

    async function refreshBugQueue() {
      const tok = getToken();
      if (!tok) return;
      try {
        const res = await fetch(`/api/bugs?t=${Date.now()}`, { headers: { Authorization: `Bearer ${tok}` } });
        const data = await res.json();
        if (res.ok && data.ok && data.is_admin) {
          bugCache = data;
          renderBugQueue();
        }
      } catch (_) {}
    }

    document.getElementById("openBugReportModalBtn")?.addEventListener("click", () => openBugModal("form"));
    document.getElementById("footerBugReportBtn")?.addEventListener("click", () => openBugModal("form"));
    document.getElementById("closeBugReportModalBtn")?.addEventListener("click", closeBugModal);
    document.getElementById("cancelBugReportBtn")?.addEventListener("click", closeBugModal);
    document.getElementById("bugReportModal")?.addEventListener("click", (ev) => {
      if (ev.target && ev.target.id === "bugReportModal") closeBugModal();
    });
    document.getElementById("bugModalTabs")?.addEventListener("click", (ev) => {
      const tab = ev.target.closest("[data-bugtab]");
      if (!tab) return;
      const t = tab.getAttribute("data-bugtab") || "form";
      switchBugTab(t);
      if (t === "mine" && getToken()) refreshMyBugs();
    });
    document.getElementById("bugReportForm")?.addEventListener("submit", async (ev) => {
      ev.preventDefault();
      const statusEl = document.getElementById("bugSubmitStatus");
      const tok = getToken();
      if (!tok) {
        if (statusEl) statusEl.textContent = "Sign in first to submit a bug report.";
        return;
      }
      const payload = {
        action: "submit",
        product: document.getElementById("bugProductSelect")?.value || "faberonline",
        category: document.getElementById("bugCategorySelect")?.value || "other",
        severity: document.getElementById("bugSeveritySelect")?.value || "normal",
        title: (document.getElementById("bugTitleInput")?.value || "").trim(),
        description: (document.getElementById("bugDescInput")?.value || "").trim(),
        repro_steps: (document.getElementById("bugReproInput")?.value || "").trim(),
        log_excerpt: document.getElementById("bugLogInput")?.value || "",
        client_version: "halostats.cc v5.16.0",
        source: "web"
      };
      if (statusEl) statusEl.textContent = "Submitting...";
      try {
        const res = await fetch("/api/bugs", {
          method: "POST",
          headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
          body: JSON.stringify(payload)
        });
        const data = await res.json();
        if (!res.ok || !data.ok) {
          if (statusEl) statusEl.textContent = data.error || "Could not submit bug report.";
          return;
        }
        document.getElementById("bugReportForm")?.reset();
        if (statusEl) statusEl.textContent = `Submitted ${data.bug_id}`;
        if (typeof showToast === "function") showToast(`Bug report submitted: ${data.bug_id}`);
        refreshMyBugs();
        switchBugTab("mine");
      } catch (_) {
        if (statusEl) statusEl.textContent = "Network error submitting bug report.";
      }
    });

    document.getElementById("refreshBugQueueBtn")?.addEventListener("click", refreshBugQueue);
    document.getElementById("adminBugProdFilter")?.addEventListener("change", (ev) => {
      bugProdFilter = ev.target.value || "all";
      renderBugQueue();
    });
    document.getElementById("adminBugFilterTabs")?.addEventListener("click", (ev) => {
      const tab = ev.target.closest("[data-bugfilter]");
      if (!tab) return;
      bugFilter = tab.getAttribute("data-bugfilter") || "open";
      document.querySelectorAll("#adminBugFilterTabs [data-bugfilter]").forEach((b) => b.classList.toggle("active", b === tab));
      renderBugQueue();
    });
    document.getElementById("adminBugQueueBody")?.addEventListener("click", async (ev) => {
      const copyBtn = ev.target.closest("[data-copy-bug-gh]");
      if (copyBtn) {
        const bid = copyBtn.getAttribute("data-copy-bug-gh");
        const b = (bugCache.bugs || []).find((x) => x.bug_id === bid);
        if (!b) return;
        const md = `### [${b.product_name || b.product}] ${b.title}\n- **Ticket:** \`${b.bug_id}\`\n- **Category / Severity:** \`${b.category}\` / \`${b.severity}\`\n- **Version:** ${b.client_version || b.source}\n- **Reporter:** ${b.reporter_name || b.reporter_id} (\`${b.reporter_id}\`)\n\n${b.description}${b.repro_steps ? `\n\n#### Steps to Reproduce\n${b.repro_steps}` : ""}${b.log_excerpt ? `\n\n#### Diagnostics (Redacted)\n\`\`\`text\n${b.log_excerpt}\n\`\`\`` : ""}`;
        try {
          await navigator.clipboard.writeText(md);
          if (typeof showToast === "function") showToast(`Copied ${bid} as GitHub Issue Markdown.`);
        } catch (_) {
          if (typeof showToast === "function") showToast("Clipboard unavailable.");
        }
        return;
      }
      const saveBtn = ev.target.closest("[data-bug-save]");
      if (!saveBtn) return;
      const tok = getToken();
      if (!tok) return;
      const bid = saveBtn.getAttribute("data-bug-save");
      const status = document.querySelector(`[data-bug-status="${bid}"]`)?.value || "open";
      const adminNotes = document.querySelector(`[data-bug-note="${bid}"]`)?.value || "";
      const res = await fetch("/api/bugs", {
        method: "POST",
        headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
        body: JSON.stringify({ action: "update_status", bug_id: bid, status, admin_notes: adminNotes })
      });
      if (res.ok) {
        if (typeof showToast === "function") showToast(`Updated ${bid} -> ${status}`);
        refreshBugQueue();
      }
    });

    const origNavModBtn = document.getElementById("navAdminModBtn");
    origNavModBtn?.addEventListener("click", () => {
      if (getToken()) refreshBugQueue();
    });

    window.FaberBugs = { openBugModal, refreshMyBugs, refreshBugQueue };
  });
})();
