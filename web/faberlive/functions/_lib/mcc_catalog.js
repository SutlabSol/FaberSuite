/**
 * Canonical 1:1 MCC-Mirrored Achievement Catalogs, Game-Tuned Stat Schemas,
 * and Per-Game Armor Customization Schemas for HaloStats.cc Multi-Game Hubs.
 *
 * Every first-party game catalog (`faberh2`, `faberh3`, `faberodst`, `faberhr`)
 * sums deterministically to exactly 1,000G server-side.
 */

export const GAME_HUB_META = {
  faberce: {
    key: "ce",
    game_id: "faberce",
    master_game_id: 1,
    name: "Halo CE",
    full_name: "Halo: Combat Evolved",
    suite_label: "FaberCE · SPV3.4 · Stubbs",
    engine: "OpenGL · game_id=1",
    accent: "#38bdf8",
    rgb: "56,189,248",
    banner: "art/card_faberce.jpg",
    tagline: "Positive progression, OpenForge studio maps & 1:1 MCC CE achievements",
    skulls: [
      "Iron", "Mythic", "Boom", "Bandanna", "Fog", "Famine",
      "Black Eye", "Eye Patch", "Recession", "Malfunction",
      "Anger", "Foreign", "Grunt Birthday"
    ]
  },
  faberh2: {
    key: "h2",
    game_id: "faberh2",
    master_game_id: 2,
    name: "Halo 2",
    full_name: "Halo 2 Classic",
    suite_label: "FaberH2 · Xbox / MCC",
    engine: "Vulkan · game_id=2",
    accent: "#48a8ff",
    rgb: "72,168,255",
    banner: "art/card_faberh2.jpg",
    tagline: "Authentic 1–50 Skill ranks, dual-wield mastery, 14 missions & 14 OG Xbox skulls",
    playlists: ["Team Hardcore", "Team Slayer", "Team Snipers", "Team SWAT", "Rumble Pit", "Big Team Battle"],
    weapons: ["BR-55 Battle Rifle", "Sniper Rifle (S2 AM)", "Energy Sword", "Dual SMGs (M7)", "Dual Needlers", "Noob Combo (PP + BR)"],
    missions: [
      { n: 1, name: "The Armory", par: "05:00" },
      { n: 2, name: "Cairo Station", par: "15:00" },
      { n: 3, name: "Outskirts", par: "15:00" },
      { n: 4, name: "Metropolis", par: "15:00" },
      { n: 5, name: "The Arbiter", par: "15:00" },
      { n: 6, name: "The Oracle", par: "20:00" },
      { n: 7, name: "Delta Halo", par: "15:00" },
      { n: 8, name: "Regret", par: "15:00" },
      { n: 9, name: "Sacred Icon", par: "15:00" },
      { n: 10, name: "Quarantine Zone", par: "15:00" },
      { n: 11, name: "Gravemind", par: "20:00" },
      { n: 12, name: "Uprising", par: "15:00" },
      { n: 13, name: "High Charity", par: "15:00" },
      { n: 14, name: "The Great Journey", par: "20:00" }
    ],
    skulls: [
      "Envy", "Assassins", "Thunderstorm", "Famine", "Catch", "Iron", "Blind",
      "Black Eye", "Tough Luck", "Ghost", "Anger", "Sputnik", "Mythic", "Grunt Birthday"
    ]
  },
  faberh3: {
    key: "h3",
    game_id: "faberh3",
    master_game_id: 3,
    name: "Halo 3",
    full_name: "Halo 3",
    suite_label: "FaberH3 · Xbox 360 / MCC",
    engine: "Vulkan · game_id=3",
    accent: "#ebb234",
    rgb: "235,178,52",
    banner: "art/card_faberh3.jpg",
    tagline: "5-Star General EXP, Highest Skill 1–50, Vidmaster Challenges & classic medals",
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
      { n: 1, name: "Sierra 117", par: 15000 },
      { n: 2, name: "Crow's Nest", par: 20000 },
      { n: 3, name: "Tsavo Highway", par: 20000 },
      { n: 4, name: "The Storm", par: 25000 },
      { n: 5, name: "Floodgate", par: 15000 },
      { n: 6, name: "The Ark", par: 35000 },
      { n: 7, name: "The Covenant", par: 40000 },
      { n: 8, name: "Cortana", par: 15000 },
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
    key: "odst",
    game_id: "faberodst",
    master_game_id: 4,
    name: "Halo 3: ODST",
    full_name: "Halo 3: ODST",
    suite_label: "FaberODST · Firefight",
    engine: "Vulkan · game_id=4",
    accent: "#f5c430",
    rgb: "245,196,48",
    banner: "art/card_faberodst.jpg",
    tagline: "8-map Firefight 200k matrix, 30/30 Sadie's Story Audio Logs & Mombasa Streets",
    firefight_maps: ["Crater", "Lost Platoon", "Rally Point", "Security Zone", "Alpha Site", "Windward", "Chasm Ten", "Last Exit"],
    missions: [
      "Mombasa Streets", "Tayari Plaza", "Uplift Reserve", "Kizingo Boulevard",
      "ONI Alpha Site", "NMPD HQ", "Kikowani Station", "Data Hive", "Coastal Highway"
    ],
    audio_log_districts: [
      "Tayari Plaza", "Uplift Reserve", "Kizingo Blvd", "ONI Alpha Site", "NMPD HQ", "Mombasa Core",
      "Sector 04", "Sector 05", "Sector 06", "Sector 07", "Sector 08", "Sector 09",
      "Sector 10", "Data Hive Entry", "Plaza North", "Bazaar West", "Rail Overpass", "Old Town",
      "Police HQ", "Parkside", "Bridge East", "Harbor Dock", "Sub-Level 2", "Sub-Level 3",
      "Metro Hub", "Kikowani Gate", "Tower Roof", "Service Bay", "Data Hive Core", "Superintendent Vault"
    ]
  },
  faberhr: {
    key: "reach",
    game_id: "faberhr",
    master_game_id: 5,
    name: "Halo: Reach",
    full_name: "Halo: Reach",
    suite_label: "FaberHR · ReXGlue / MCC",
    engine: "Vulkan · game_id=5",
    accent: "#78c6e0",
    rgb: "120,198,224",
    banner: "art/card_faberhr.jpg",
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

// --- 1:1 MCC-Mirrored Achievement Definitions (Each Title Sums Exactly to 1,000G) ---

export const MCC_ACHIEVEMENT_DEFS = {
  faberh2: [
    // Campaign 14 missions (280G)
    { key: "h2_armory", name: "Back in the Fight", desc: "Complete The Armory.", g: 10, cat: "campaign" },
    { key: "h2_cairo", name: "Cairo Station", desc: "Complete Cairo Station on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_outskirts", name: "Outskirts", desc: "Complete Outskirts on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_metropolis", name: "Metropolis", desc: "Complete Metropolis on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_arbiter", name: "The Arbiter", desc: "Complete The Arbiter on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_oracle", name: "The Oracle", desc: "Complete The Oracle on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_delta_halo", name: "Delta Halo", desc: "Complete Delta Halo on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_regret", name: "Regret", desc: "Complete Regret on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_sacred_icon", name: "Sacred Icon", desc: "Complete Sacred Icon on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_quarantine", name: "Quarantine Zone", desc: "Complete Quarantine Zone on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_gravemind", name: "Gravemind", desc: "Complete Gravemind on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_uprising", name: "Uprising", desc: "Complete Uprising on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_high_charity", name: "High Charity", desc: "Complete High Charity on any difficulty.", g: 20, cat: "campaign" },
    { key: "h2_great_journey", name: "The Great Journey", desc: "Complete The Great Journey on any difficulty.", g: 30, cat: "campaign" },
    // Difficulty & Mastery (270G)
    { key: "h2_normal", name: "Warrior", desc: "Complete Halo 2 on Normal.", g: 30, cat: "campaign" },
    { key: "h2_heroic", name: "Hero", desc: "Complete Halo 2 on Heroic.", g: 50, cat: "campaign" },
    { key: "h2_legendary", name: "Legend", desc: "Complete every Halo 2 mission on Legendary.", g: 80, cat: "campaign" },
    { key: "h2_monopolized", name: "Monopolized", desc: "Beat Halo 2 on Legendary in under 3 hours cumulative time.", g: 50, cat: "campaign" },
    { key: "h2_laso", name: "Back for More", desc: "Complete the Halo 2 LASO Campaign playlist.", g: 60, cat: "laso" },
    // Skulls & Secrets (160G)
    { key: "h2_skull_envy", name: "Envy", desc: "Recover the Envy skull in Delta Halo.", g: 15, cat: "skull" },
    { key: "h2_skull_iwhbyd", name: "IWHBYD? No, Envy!", desc: "Find all 14 original Xbox skulls across Halo 2 campaign.", g: 65, cat: "skull" },
    { key: "h2_scarab_gun", name: "Scarab Gun Hunter", desc: "Locate and fire the secret Scarab Gun in Metropolis.", g: 30, cat: "campaign" },
    { key: "h2_terminals", name: "A New Dawn", desc: "View all Halo 2 terminals.", g: 25, cat: "campaign" },
    { key: "h2_toy", name: "Toybox", desc: "Find the hidden Halo 2 Easter egg toy.", g: 25, cat: "campaign" },
    // Multiplayer & 1-50 Skill (290G)
    { key: "h2_skill_20", name: "Up and Coming", desc: "Reach Skill Level 20 in any ranked Halo 2 playlist.", g: 25, cat: "multiplayer" },
    { key: "h2_skill_40", name: "Flaming Ninja", desc: "Reach Skill Level 40+ in any ranked Halo 2 playlist.", g: 50, cat: "multiplayer" },
    { key: "h2_bxr", name: "BXR Purist", desc: "Win 10 Team Hardcore games on Lockout, Midship, or Sanctuary.", g: 30, cat: "multiplayer" },
    { key: "h2_dual_threat", name: "Dual Threat", desc: "Score 100 kills while dual-wielding in Halo 2 multiplayer.", g: 35, cat: "multiplayer" },
    { key: "h2_killtacular", name: "Killtacular", desc: "Earn a Killtacular medal in Halo 2 multiplayer.", g: 30, cat: "multiplayer" },
    { key: "h2_extermination", name: "Extermination", desc: "Wipe an entire enemy team in Halo 2.", g: 40, cat: "multiplayer" },
    { key: "h2_running_riot", name: "Running Riot", desc: "Score 15 consecutive kills without dying.", g: 30, cat: "multiplayer" },
    { key: "h2_wins_100", name: "King of the Lockout", desc: "Win 100 Halo 2 matchmaking or dedicated matches.", g: 50, cat: "multiplayer" }
  ],
  faberh3: [
    // Campaign 9 missions (270G)
    { key: "h3_sierra", name: "Landfall", desc: "Complete Sierra 117 on any difficulty.", g: 25, cat: "campaign" },
    { key: "h3_crows_nest", name: "Holdout", desc: "Complete Crow's Nest on any difficulty.", g: 25, cat: "campaign" },
    { key: "h3_tsavo", name: "The Road", desc: "Complete Tsavo Highway on any difficulty.", g: 25, cat: "campaign" },
    { key: "h3_storm", name: "Assault", desc: "Complete The Storm on any difficulty.", g: 30, cat: "campaign" },
    { key: "h3_floodgate", name: "Cleansing", desc: "Complete Floodgate on any difficulty.", g: 25, cat: "campaign" },
    { key: "h3_ark", name: "Refuge", desc: "Complete The Ark on any difficulty.", g: 35, cat: "campaign" },
    { key: "h3_covenant", name: "Last Stand", desc: "Complete The Covenant on any difficulty.", g: 35, cat: "campaign" },
    { key: "h3_cortana", name: "The Key", desc: "Complete Cortana on any difficulty.", g: 30, cat: "campaign" },
    { key: "h3_halo", name: "Return", desc: "Complete Halo on any difficulty.", g: 40, cat: "campaign" },
    // Difficulty, Par & LASO (260G)
    { key: "h3_normal", name: "Campaign Complete: Normal", desc: "Finish Halo 3 on Normal.", g: 25, cat: "campaign" },
    { key: "h3_heroic", name: "Campaign Complete: Heroic", desc: "Finish Halo 3 on Heroic.", g: 45, cat: "campaign" },
    { key: "h3_legendary", name: "Finish the Fight", desc: "Complete Halo 3 on Legendary.", g: 80, cat: "campaign" },
    { key: "h3_devastating", name: "Devastating", desc: "Beat Halo 3 on Legendary in under 3 hours.", g: 50, cat: "campaign" },
    { key: "h3_laso", name: "Headhunter (H3 LASO)", desc: "Complete the Halo 3 LASO Campaign playlist.", g: 60, cat: "laso" },
    // Vidmasters & Skulls (200G)
    { key: "h3_vid_annual", name: "Vidmaster: Annual", desc: "4-player Ghost run on Halo (Legendary, Iron).", g: 50, cat: "vidmaster" },
    { key: "h3_vid_lightswitch", name: "Vidmaster: Lightswitch", desc: "Reach Lieutenant in any EXP playlist.", g: 30, cat: "vidmaster" },
    { key: "h3_vid_brainpan", name: "Vidmaster: Brainpan", desc: "Collect all Mythic map pack skulls.", g: 35, cat: "vidmaster" },
    { key: "h3_vid_seven", name: "Vidmaster: 7 on the 7th", desc: "Enter a playlist with 7 EXP on the 7th.", g: 25, cat: "vidmaster" },
    { key: "h3_skulls_all", name: "Skull Collector (13)", desc: "Recover all 13 Gold & Silver Halo 3 skulls.", g: 40, cat: "skull" },
    { key: "h3_who_needs", name: "Who Needs Them?", desc: "Beat The Ark on Legendary without a Scorpion or Prowler.", g: 20, cat: "campaign" },
    // Multiplayer & Medals (270G)
    { key: "h3_graduate", name: "Graduate", desc: "Earn 5 EXP or reach Skill 10 in Halo 3.", g: 20, cat: "multiplayer" },
    { key: "h3_skill_40", name: "Spartan Officer", desc: "Reach Highest Skill 40 or 5-Star General.", g: 50, cat: "multiplayer" },
    { key: "h3_overkill", name: "Overkill (H3)", desc: "Kill 4 enemies within 4 seconds in ranked FFA.", g: 30, cat: "multiplayer" },
    { key: "h3_steppin_razor", name: "Steppin' Razor", desc: "Triple Kill with Energy Sword in ranked FFA.", g: 30, cat: "multiplayer" },
    { key: "h3_two_for_one", name: "Two for One", desc: "Double Kill with a single Spartan Laser shot.", g: 30, cat: "multiplayer" },
    { key: "h3_next_time", name: "Maybe Next Time Buddy", desc: "Board the same vehicle within 10s of being boarded.", g: 25, cat: "multiplayer" },
    { key: "h3_perfection", name: "Flawless Victory", desc: "Earn a Perfection medal (15+ kills, 0 deaths).", g: 45, cat: "multiplayer" },
    { key: "h3_forge_pub", name: "Architect of Valhalla", desc: "Save and share a Halo 3 Forge map or Theater film.", g: 40, cat: "multiplayer" }
  ],
  faberodst: [
    // Campaign & Clues (310G)
    { key: "odst_tayari", name: "Tayari Plaza", desc: "Complete Tayari Plaza.", g: 25, cat: "campaign" },
    { key: "odst_uplift", name: "Uplift Reserve", desc: "Complete Uplift Reserve.", g: 25, cat: "campaign" },
    { key: "odst_kizingo", name: "Kizingo Boulevard", desc: "Complete Kizingo Boulevard.", g: 25, cat: "campaign" },
    { key: "odst_alpha", name: "ONI Alpha Site", desc: "Complete ONI Alpha Site.", g: 25, cat: "campaign" },
    { key: "odst_nmpd", name: "NMPD HQ", desc: "Complete NMPD HQ.", g: 25, cat: "campaign" },
    { key: "odst_kikowani", name: "Kikowani Station", desc: "Complete Kikowani Station.", g: 25, cat: "campaign" },
    { key: "odst_data_hive", name: "Data Hive", desc: "Complete Data Hive.", g: 30, cat: "campaign" },
    { key: "odst_coastal", name: "Coastal Highway", desc: "Complete Coastal Highway.", g: 30, cat: "campaign" },
    { key: "odst_legendary", name: "Like a Boss", desc: "Complete Halo 3: ODST on Legendary.", g: 80, cat: "campaign" },
    { key: "odst_smooth_jazz", name: "Smooth Jazz", desc: "Complete Data Hive undetected in the first hall.", g: 20, cat: "campaign" },
    // Audio Logs & Vidmasters (290G)
    { key: "odst_logs_10", name: "Listener", desc: "Find 10 Sadie's Story Audio Logs.", g: 20, cat: "campaign" },
    { key: "odst_logs_20", name: "Investigator", desc: "Find 20 Sadie's Story Audio Logs.", g: 30, cat: "campaign" },
    { key: "odst_audiophile", name: "Audiophile", desc: "Find all 30 Sadie's Story Audio Logs in New Mombasa.", g: 60, cat: "campaign" },
    { key: "odst_vid_endure", name: "Vidmaster: Endure", desc: "Pass the 4th set in 4-player Heroic Firefight.", g: 60, cat: "vidmaster" },
    { key: "odst_vid_deja_vu", name: "Vidmaster: Déjà Vu", desc: "Complete Coastal Highway on 4-player Legendary w/ Iron.", g: 60, cat: "vidmaster" },
    { key: "odst_vid_classic", name: "Vidmaster: Classic", desc: "Finish any level solo Legendary without firing or grenades.", g: 60, cat: "laso" },
    // Firefight 200k Matrix — 8 Maps x 50G = 400G
    { key: "odst_ff_crater", name: "Firefight: Crater (200k)", desc: "Score over 200,000 points on Crater.", g: 50, cat: "firefight" },
    { key: "odst_ff_lost", name: "Firefight: Lost Platoon (200k)", desc: "Score over 200,000 points on Lost Platoon.", g: 50, cat: "firefight" },
    { key: "odst_ff_rally", name: "Firefight: Rally Point (200k)", desc: "Score over 200,000 points on Rally Point.", g: 50, cat: "firefight" },
    { key: "odst_ff_security", name: "Firefight: Security Zone (200k)", desc: "Score over 200,000 points on Security Zone.", g: 50, cat: "firefight" },
    { key: "odst_ff_alpha", name: "Firefight: Alpha Site (200k)", desc: "Score over 200,000 points on Alpha Site.", g: 50, cat: "firefight" },
    { key: "odst_ff_windward", name: "Firefight: Windward (200k)", desc: "Score over 200,000 points on Windward.", g: 50, cat: "firefight" },
    { key: "odst_ff_chasm", name: "Firefight: Chasm Ten (200k)", desc: "Score over 200,000 points on Chasm Ten.", g: 50, cat: "firefight" },
    { key: "odst_ff_last_exit", name: "Firefight: Last Exit (200k)", desc: "Score over 200,000 points on Last Exit.", g: 50, cat: "firefight" }
  ],
  faberhr: [
    // Campaign & Iconic (460G)
    { key: "hr_winter", name: "Winter Contingency", desc: "Complete Winter Contingency.", g: 25, cat: "campaign" },
    { key: "hr_oni", name: "ONI: Sword Base", desc: "Complete ONI: Sword Base.", g: 25, cat: "campaign" },
    { key: "hr_nightfall", name: "Nightfall", desc: "Complete Nightfall.", g: 25, cat: "campaign" },
    { key: "hr_tip", name: "Tip of the Spear", desc: "Complete Tip of the Spear.", g: 25, cat: "campaign" },
    { key: "hr_long_night", name: "Long Night of Solace", desc: "Complete Long Night of Solace.", g: 30, cat: "campaign" },
    { key: "hr_exodus", name: "Exodus", desc: "Complete Exodus.", g: 25, cat: "campaign" },
    { key: "hr_new_alex", name: "New Alexandria", desc: "Complete New Alexandria.", g: 25, cat: "campaign" },
    { key: "hr_package", name: "The Package", desc: "Complete The Package.", g: 25, cat: "campaign" },
    { key: "hr_pillar", name: "The Pillar of Autumn", desc: "Complete The Pillar of Autumn.", g: 30, cat: "campaign" },
    { key: "hr_monument", name: "A Monument to All Your Sins", desc: "Complete every Halo: Reach mission on Legendary, solo.", g: 90, cat: "campaign" },
    { key: "hr_hear_me_beg", name: "If They Came to Hear Me Beg", desc: "Assassinate an Elite to survive a fatal fall.", g: 40, cat: "campaign" },
    { key: "hr_banshees", name: "Banshees, Fast and Low", desc: "Hijack a Banshee during the campaign.", g: 15, cat: "campaign" },
    { key: "hr_keep_clean", name: "Keep It Clean", desc: "Kill 7 Moa during Winter Contingency.", g: 20, cat: "campaign" },
    { key: "hr_laso", name: "Just a Scratch", desc: "Complete the Halo: Reach LASO Campaign playlist.", g: 60, cat: "laso" },
    // Firefight & Credits (240G)
    { key: "hr_ff_100k", name: "Crowdsourcing", desc: "Score 100,000 points in a Firefight match.", g: 30, cat: "firefight" },
    { key: "hr_ff_1m", name: "Heat in the Pipe", desc: "Score 1,000,000 points in a Firefight match.", g: 70, cat: "firefight" },
    { key: "hr_cr_1m", name: "Lieutenant Colonel", desc: "Earn 1,000,000 lifetime Credits (cR).", g: 40, cat: "multiplayer" },
    { key: "hr_yes_sensei", name: "Yes, Sensei", desc: "Reach Brigadier Grade 3 or earn 4M Credits (cR).", g: 50, cat: "multiplayer" },
    { key: "hr_onyx_comm", name: "Onyx Standard", desc: "Promote any Commendation to Onyx tier.", g: 50, cat: "multiplayer" },
    // Multiplayer / Arena / Invasion (300G)
    { key: "hr_big_leagues", name: "Ready for the Big Leagues", desc: "Place in Onyx Division in an Arena season.", g: 60, cat: "multiplayer" },
    { key: "hr_invasion", name: "Skunked!", desc: "Win 10 Invasion 6v6 matches.", g: 40, cat: "multiplayer" },
    { key: "hr_assassination", name: "You Ate All the Chips", desc: "Score 25 assassinations in Halo: Reach multiplayer.", g: 40, cat: "multiplayer" },
    { key: "hr_armory_50", name: "Armory Collector", desc: "Unlock 50% of Noble Team Armory items.", g: 60, cat: "multiplayer" },
    { key: "hr_btb_wins", name: "Hemorrhage Hero", desc: "Win 25 Big Team Battle or Team Slayer matches.", g: 50, cat: "multiplayer" },
    { key: "hr_forge_world", name: "Forge World Architect", desc: "Save or playtest a custom map on Forge World.", g: 50, cat: "multiplayer" }
  ]
};

// Flat key->points map matching ACHIEVEMENT_CATALOGS contract in security.js
export const MCC_ACHIEVEMENT_POINTS = Object.fromEntries(
  Object.entries(MCC_ACHIEVEMENT_DEFS).map(([gid, defs]) => [
    gid,
    Object.fromEntries(defs.map((d) => [d.key, d.g]))
  ])
);

// --- Per-Game Armor Customization Schemas (Independent Per Title) ---

export const ARMOR_SCHEMAS = {
  faberce: {
    variant: ["Mark V Classic", "SPV3 Mark V", "CE Anniversary"],
    color: ["#4d7c0f", "#475569", "#2563eb", "#38bdf8", "#dc2626", "#f5b041", "#d97706", "#e2e8f0"],
    trim: ["#f5b041", "#38bdf8", "#e2e8f0", "#dc2626", "#475569", "#4d7c0f"],
    visor: ["#f5b041", "#cbd5e1", "#38bdf8", "#1e293b"]
  },
  faberh2: {
    species: ["Spartan", "Elite"],
    primary: ["#2563eb", "#475569", "#4d7c0f", "#38bdf8", "#dc2626", "#f5b041", "#7c3aed", "#e2e8f0"],
    secondary: ["#e2e8f0", "#f5b041", "#38bdf8", "#dc2626", "#475569", "#0f172a"],
    visor: ["#f5b041", "#cbd5e1", "#38bdf8", "#1e293b"]
  },
  faberh3: {
    species: ["Spartan", "Elite"],
    helmet: ["Mark VI", "Recon", "Hayabusa", "EOD", "EVA", "Rogue", "Security", "ODST"],
    chest: ["Mark VI", "Katana", "CQB", "Scout", "Hayabusa", "EOD"],
    leftShoulder: ["Mark VI", "Hayabusa", "EVA", "Security", "CQB"],
    rightShoulder: ["Mark VI", "Hayabusa", "EVA", "Security", "CQB"],
    primary: ["#475569", "#2563eb", "#4d7c0f", "#38bdf8", "#dc2626", "#f5b041", "#0f172a", "#e2e8f0"],
    secondary: ["#38bdf8", "#f5b041", "#e2e8f0", "#dc2626", "#475569", "#0f172a"],
    visor: ["#f5b041", "#cbd5e1", "#38bdf8", "#1e293b"]
  },
  faberodst: {
    character: ["The Rookie", "Buck", "Dare", "Dutch", "Mickey", "Romeo", "Johnson"],
    helmet: ["On", "Off"],
    primary: ["#475569", "#0f172a", "#4d7c0f", "#2563eb", "#dc2626", "#d97706"],
    trim: ["#f5c430", "#38bdf8", "#e2e8f0", "#dc2626", "#475569"],
    visor: ["#38bdf8", "#f5b041", "#cbd5e1", "#1e293b"],
    visrColor: ["Amber (Classic)", "Tactical Cyan", "Crimson", "Emerald", "Silver"]
  },
  faberhr: {
    species: ["Spartan", "Elite"],
    helmet: ["Mark V [B]", "Recon", "Gungnir", "EVA [C]", "Emile", "Carter", "ODST"],
    attachment: ["None", "UA/HUL[3]", "CNM", "TAC/RS/WP", "UA/FC-I[2]"],
    chest: ["Default", "Tactical/Patrol", "HP/Halo", "UA/Base Security", "Collar/Grenadier"],
    leftShoulder: ["Default", "FJ/PARA", "Security", "Sniper", "Commando"],
    rightShoulder: ["Default", "FJ/PARA", "Security", "Kukri", "Operator"],
    visor: ["Gold", "Silver", "Blue", "Black"],
    effect: ["None", "Blue Flames", "Inclement Weather", "Grunt Birthday Party", "Pestilence", "Hearts"],
    voice: ["Noble Six", "Carter", "Kat", "Jun", "Emile", "Jorge", "Buck", "Cortana"],
    primary: ["#0f172a", "#475569", "#2563eb", "#4d7c0f", "#38bdf8", "#dc2626", "#f5b041", "#e2e8f0"],
    secondary: ["#78c6e0", "#f5b041", "#38bdf8", "#e2e8f0", "#dc2626", "#475569"]
  }
};

export const DEFAULT_ARMOR_LOADOUTS = {
  faberce: { variant: "Mark V Classic", color: "#4d7c0f", trim: "#f5b041", visor: "#f5b041" },
  faberh2: { species: "Spartan", primary: "#2563eb", secondary: "#e2e8f0", visor: "#f5b041" },
  faberh3: { species: "Spartan", helmet: "Mark VI", chest: "Mark VI", leftShoulder: "Mark VI", rightShoulder: "Mark VI", primary: "#475569", secondary: "#38bdf8", visor: "#f5b041" },
  faberodst: { character: "The Rookie", helmet: "On", primary: "#475569", trim: "#f5c430", visor: "#38bdf8", visrColor: "Amber (Classic)" },
  faberhr: { species: "Spartan", helmet: "Mark V [B]", attachment: "None", chest: "Default", leftShoulder: "Default", rightShoulder: "Default", visor: "Gold", effect: "None", voice: "Noble Six", primary: "#0f172a", secondary: "#78c6e0" }
};

export function sanitizeGameArmor(gameId, raw) {
  const schema = ARMOR_SCHEMAS[gameId];
  const defaults = DEFAULT_ARMOR_LOADOUTS[gameId];
  if (!schema || !defaults) return null;
  const src = (raw && typeof raw === "object" && !Array.isArray(raw)) ? raw : {};
  const out = {};
  for (const [field, allowed] of Object.entries(schema)) {
    const val = String(src[field] ?? defaults[field]);
    out[field] = allowed.includes(val) ? val : defaults[field];
  }
  return out;
}

export function sanitizeGlobalIdentity(raw) {
  const src = (raw && typeof raw === "object" && !Array.isArray(raw)) ? raw : {};
  const rawTag = String(src.service_tag ?? src.tag ?? "FABR").toUpperCase().replace(/[^A-Z0-9]/g, "").slice(0, 4);
  return {
    nameplate: Math.max(0, Math.min(511, Math.floor(Number(src.nameplate ?? 0)))),
    emblem_fg: Math.max(0, Math.min(195, Math.floor(Number(src.emblem_fg ?? src.fg ?? 0)))),
    emblem_bg: Math.max(0, Math.min(15, Math.floor(Number(src.emblem_bg ?? src.bg ?? 1)))),
    emblem_toggle: Number(src.emblem_toggle ?? src.toggle ?? 1) ? 1 : 0,
    emblem_c1: Math.max(0, Math.min(17, Math.floor(Number(src.emblem_c1 ?? src.c1 ?? 11)))),
    emblem_c2: Math.max(0, Math.min(17, Math.floor(Number(src.emblem_c2 ?? src.c2 ?? 0)))),
    emblem_c3: Math.max(0, Math.min(17, Math.floor(Number(src.emblem_c3 ?? src.c3 ?? 3)))),
    service_tag: rawTag || "FABR"
  };
}
