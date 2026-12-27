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
    // Authentic Xbox 360 Halo 3 Base SPA (49 achievements = exactly 1,000G)
    { key: "h3_sierra", spa_id: 0x06, name: "Landfall", desc: "Completed the first mission of the Campaign.", g: 20, cat: "campaign" },
    { key: "h3_crows_nest", spa_id: 0x07, name: "Holdout", desc: "Completed the second mission of the Campaign.", g: 20, cat: "campaign" },
    { key: "h3_tsavo", spa_id: 0x08, name: "The Road", desc: "Completed the third mission of the Campaign.", g: 20, cat: "campaign" },
    { key: "h3_storm", spa_id: 0x09, name: "Assault", desc: "Completed the fourth mission of the Campaign.", g: 30, cat: "campaign" },
    { key: "h3_floodgate", spa_id: 0x0A, name: "Cleansing", desc: "Completed the fifth mission of the Campaign.", g: 30, cat: "campaign" },
    { key: "h3_ark", spa_id: 0x0B, name: "Refuge", desc: "Completed the sixth mission of the Campaign.", g: 30, cat: "campaign" },
    { key: "h3_covenant", spa_id: 0x0C, name: "Last Stand", desc: "Completed the seventh mission of the Campaign.", g: 40, cat: "campaign" },
    { key: "h3_cortana", spa_id: 0x0D, name: "The Key", desc: "Completed the eighth mission of the Campaign.", g: 40, cat: "campaign" },
    { key: "h3_halo", spa_id: 0x0E, name: "Return", desc: "Completed the final mission of the Campaign.", g: 50, cat: "campaign" },
    { key: "h3_normal", spa_id: 0x10, name: "Campaign Complete: Normal", desc: "Completed the Campaign on Normal difficulty.", g: 125, cat: "campaign" },
    { key: "h3_heroic", spa_id: 0x11, name: "Campaign Complete: Heroic", desc: "Completed the Campaign on Heroic difficulty.", g: 125, cat: "campaign" },
    { key: "h3_legendary", spa_id: 0x12, name: "Campaign Complete: Legendary", desc: "Completed the Campaign on Legendary difficulty.", g: 125, cat: "campaign" },
    { key: "h3_skull_iron", spa_id: 0x13, name: "Iron", desc: "Claimed Iron skull.", g: 10, cat: "skull" },
    { key: "h3_skull_black_eye", spa_id: 0x14, name: "Black Eye", desc: "Claimed Black Eye skull.", g: 10, cat: "skull" },
    { key: "h3_skull_tough_luck", spa_id: 0x15, name: "Tough Luck", desc: "Claimed Tough Luck skull.", g: 10, cat: "skull" },
    { key: "h3_skull_catch", spa_id: 0x16, name: "Catch", desc: "Claimed Catch skull.", g: 10, cat: "skull" },
    { key: "h3_skull_fog", spa_id: 0x17, name: "Fog", desc: "Claimed Fog skull.", g: 10, cat: "skull" },
    { key: "h3_skull_famine", spa_id: 0x18, name: "Famine", desc: "Claimed Famine skull.", g: 10, cat: "skull" },
    { key: "h3_skull_thunderstorm", spa_id: 0x19, name: "Thunderstorm", desc: "Claimed Thunderstorm skull.", g: 10, cat: "skull" },
    { key: "h3_skull_tilt", spa_id: 0x1A, name: "Tilt", desc: "Claimed Tilt skull.", g: 10, cat: "skull" },
    { key: "h3_skull_mythic", spa_id: 0x1B, name: "Mythic", desc: "Claimed Mythic skull.", g: 10, cat: "skull" },
    { key: "h3_graduate", spa_id: 0x1F, name: "Graduate", desc: "Graduated from basic training. Stick with it to earn your Spartan Insignia.", g: 10, cat: "multiplayer" },
    { key: "h3_unsc_spartan", spa_id: 0x20, name: "UNSC Spartan", desc: "Promoted to Sergeant. Proven in combat, you are a Spartan.", g: 15, cat: "multiplayer" },
    { key: "h3_skill_40", spa_id: 0x21, name: "Spartan Officer", desc: "True veteran of many battles, you are a Spartan Officer.", g: 25, cat: "multiplayer" },
    { key: "h3_two_for_one", spa_id: 0x22, name: "Two for One", desc: "Scored a Double Kill with a single spartan laser shot in a ranked free for all playlist.", g: 5, cat: "multiplayer" },
    { key: "h3_too_close", spa_id: 0x23, name: "Too Close to the Sun", desc: "Destroyed a banshee with the spartan laser or missile pod in a ranked playlist or in campaign.", g: 5, cat: "multiplayer" },
    { key: "h3_triple_kill", spa_id: 0x24, name: "Triple Kill", desc: "Killed 3 enemies within 4 seconds of one another in a ranked free for all playlist.", g: 5, cat: "multiplayer" },
    { key: "h3_overkill", spa_id: 0x25, name: "Overkill", desc: "Killed 4 enemies within 4 seconds of one another in a ranked free for all playlist.", g: 5, cat: "multiplayer" },
    { key: "h3_lee_r_wilson", spa_id: 0x26, name: "Lee R Wilson Memorial", desc: "Scored 5 grenade sticks in any ranked free for all playlist.", g: 5, cat: "multiplayer" },
    { key: "h3_some_chop", spa_id: 0x28, name: "We're in for some Chop", desc: "Destroyed an enemy vehicle with equipment in a ranked playlist or in campaign.", g: 5, cat: "multiplayer" },
    { key: "h3_killing_frenzy", spa_id: 0x2A, name: "Killing Frenzy", desc: "Killed 10 enemies without dying in any ranked free for all playlist.", g: 5, cat: "multiplayer" },
    { key: "h3_steppin_razor", spa_id: 0x2B, name: "Steppin' Razor", desc: "Scored a Triple Kill with the sword in a ranked free for all playlist.", g: 5, cat: "multiplayer" },
    { key: "h3_mongoose_mowdown", spa_id: 0x2C, name: "Mongoose Mowdown", desc: "Splattered an enemy with the mongoose in a ranked free for all playlist.", g: 5, cat: "multiplayer" },
    { key: "h3_up_close", spa_id: 0x2D, name: "Up Close and Personal", desc: "Killed 5 enemies by melee or assassination in a ranked free for all playlist.", g: 5, cat: "multiplayer" },
    { key: "h3_pink_mist", spa_id: 0x2E, name: "Fear the Pink Mist", desc: "Killed 5 enemies with the needler in a ranked free for all playlist or in campaign.", g: 5, cat: "multiplayer" },
    { key: "h3_headshot_honcho", spa_id: 0x30, name: "Headshot Honcho", desc: "Killed 10 enemies with headshots in a ranked free for all playlist or in campaign.", g: 5, cat: "multiplayer" },
    { key: "h3_used_car", spa_id: 0x31, name: "Used Car Salesman", desc: "Destroyed a vehicle that has three enemies in it in a ranked playlist or in campaign.", g: 5, cat: "multiplayer" },
    { key: "h3_marathon_man", spa_id: 0x33, name: "Marathon Man", desc: "Accessed all Terminals in the Campaign.", g: 40, cat: "campaign" },
    { key: "h3_mvp", spa_id: 0x34, name: "MVP", desc: "Earned the MVP in a ranked playlist.", g: 5, cat: "multiplayer" },
    { key: "h3_next_time", spa_id: 0x35, name: "Maybe Next Time Buddy", desc: "Boarded the same vehicle within 10 seconds after being boarded in any free for all playlist.", g: 5, cat: "multiplayer" },
    { key: "h3_meta_guerilla", spa_id: 0x36, name: "Guerilla", desc: "Earned over 15,000 points in the Campaign meta-game on the first mission.", g: 10, cat: "campaign" },
    { key: "h3_meta_demon", spa_id: 0x37, name: "Demon", desc: "Earned over 15,000 points in the Campaign meta-game on the second mission.", g: 10, cat: "campaign" },
    { key: "h3_meta_cavalier", spa_id: 0x38, name: "Cavalier", desc: "Earned over 15,000 points in the Campaign meta-game on the third mission.", g: 10, cat: "campaign" },
    { key: "h3_meta_askar", spa_id: 0x39, name: "Askar", desc: "Earned over 15,000 points in the Campaign meta-game on the fourth mission.", g: 10, cat: "campaign" },
    { key: "h3_meta_exterminator", spa_id: 0x3A, name: "Exterminator", desc: "Earned over 15,000 points in the Campaign meta-game on the fifth mission.", g: 10, cat: "campaign" },
    { key: "h3_meta_ranger", spa_id: 0x3B, name: "Ranger", desc: "Earned over 50,000 points in the Campaign meta-game on the sixth mission.", g: 10, cat: "campaign" },
    { key: "h3_meta_vanguard", spa_id: 0x3C, name: "Vanguard", desc: "Earned over 50,000 points in the Campaign meta-game on the seventh mission.", g: 10, cat: "campaign" },
    { key: "h3_meta_orpheus", spa_id: 0x3D, name: "Orpheus", desc: "Earned over 15,000 points in the Campaign meta-game on the eighth mission.", g: 10, cat: "campaign" },
    { key: "h3_meta_reclaimer", spa_id: 0x3E, name: "Reclaimer", desc: "Earned over 15,000 points in the Campaign meta-game on the final mission.", g: 10, cat: "campaign" },
    // Halo 3 Vidmaster Challenges (0G DLC entries so base catalog stays exactly 1,000G)
    { key: "h3_vid_lightswitch", spa_id: 0x56, name: "Vidmaster: Lightswitch", desc: "Reach Lieutenant in any EXP playlist.", g: 0, cat: "vidmaster" },
    { key: "h3_vid_seven", spa_id: 0x57, name: "Vidmaster: 7 on the 7th", desc: "Enter a playlist with 7 EXP on the 7th.", g: 0, cat: "vidmaster" },
    { key: "h3_vid_annual", spa_id: 0x58, name: "Vidmaster: Annual", desc: "4-player Ghost run on Halo (Legendary, Iron).", g: 0, cat: "vidmaster" },
    { key: "h3_vid_brainpan", spa_id: 0x59, name: "Vidmaster: Brainpan", desc: "Collect all Mythic map pack skulls.", g: 0, cat: "vidmaster" }
  ],
  faberodst: [
    // Authentic Xbox 360 Halo 3: ODST SPA (47 achievements = exactly 1,000G)
    { key: "odst_heal_up", spa_id: 0x3F, name: "Heal Up", desc: "Found the first Medical Kiosk and healed yourself.", g: 5, cat: "campaign" },
    { key: "odst_tourist", spa_id: 0x40, name: "Tourist", desc: "Accessed and downloaded the city map to your VISR.", g: 5, cat: "campaign" },
    { key: "odst_dark_times", spa_id: 0x41, name: "Dark Times", desc: "Killed 5 enemies while using VISR mode.", g: 5, cat: "campaign" },
    { key: "odst_boom_headshot", spa_id: 0x42, name: "Boom, Headshot", desc: "Got 10 automag headshot kills in any level.", g: 5, cat: "campaign" },
    { key: "odst_stunning", spa_id: 0x43, name: "Stunning!", desc: "Stunned a vehicle with an overcharged plasma pistol and quickly killed the driver.", g: 5, cat: "campaign" },
    { key: "odst_ewww_sticky", spa_id: 0x44, name: "Ewww, Sticky", desc: "Got 5 sticky grenade kills in any level.", g: 5, cat: "campaign" },
    { key: "odst_my_clothes", spa_id: 0x45, name: "My Clothes!", desc: "Plasma Pistol Overcharged and quickly killed 10 Brutes.", g: 5, cat: "campaign" },
    { key: "odst_pink_deadly", spa_id: 0x46, name: "Pink and Deadly", desc: "Got 10 Needler supercombine kills on any covenant.", g: 5, cat: "campaign" },
    { key: "odst_trading_down", spa_id: 0x47, name: "Trading Down", desc: "Traded weapons with a fellow character.", g: 5, cat: "campaign" },
    { key: "odst_headcase", spa_id: 0x48, name: "Headcase", desc: "Finished any level with at least one Skull activated.", g: 5, cat: "campaign" },
    { key: "odst_tayari", spa_id: 0x49, name: "Tayari Plaza", desc: "Completed Tayari Plaza and unlocked the Buck character in Firefight.", g: 30, cat: "campaign" },
    { key: "odst_uplift", spa_id: 0x4A, name: "Uplift Reserve", desc: "Completed Uplift Reserve and unlocked the Dutch character in Firefight.", g: 30, cat: "campaign" },
    { key: "odst_kizingo", spa_id: 0x4B, name: "Kizingo Boulevard", desc: "Completed Kizingo Blvd. and unlocked the Mickey character in Firefight.", g: 30, cat: "campaign" },
    { key: "odst_alpha", spa_id: 0x4C, name: "ONI Alpha Site", desc: "Completed ONI Alpha Site and unlocked the Alpha Site Firefight mission.", g: 30, cat: "campaign" },
    { key: "odst_nmpd", spa_id: 0x4D, name: "NMPD HQ", desc: "Completed NMPD HQ and unlocked the Romeo character in Firefight.", g: 30, cat: "campaign" },
    { key: "odst_kikowani", spa_id: 0x4E, name: "Kikowani Station", desc: "Completed Kikowani Station on Normal, Heroic, or Legendary.", g: 30, cat: "campaign" },
    { key: "odst_data_hive", spa_id: 0x4F, name: "Data Hive", desc: "Completed Data Hive and unlocked the Chasm Ten Firefight mission.", g: 50, cat: "campaign" },
    { key: "odst_coastal", spa_id: 0x50, name: "Coastal Highway", desc: "Completed Coastal Highway and unlocked the Last Exit Firefight mission.", g: 50, cat: "campaign" },
    { key: "odst_normal", spa_id: 0x51, name: "Campaign Complete: Normal", desc: "Completed the Campaign on Normal difficulty.", g: 100, cat: "campaign" },
    { key: "odst_heroic", spa_id: 0x52, name: "Campaign Complete: Heroic", desc: "Completed the Campaign on Heroic difficulty.", g: 100, cat: "campaign" },
    { key: "odst_legendary", spa_id: 0x53, name: "Campaign Complete: Legendary", desc: "Completed Legendary and unlocked the Dare character in Firefight.", g: 100, cat: "campaign" },
    { key: "odst_junior_detective", spa_id: 0x54, name: "Junior Detective", desc: "Found the first clue unraveling the mystery.", g: 10, cat: "campaign" },
    { key: "odst_gumshoe", spa_id: 0x55, name: "Gumshoe", desc: "Found the 3rd clue unraveling the mystery, alone or with another ODST.", g: 10, cat: "campaign" },
    { key: "odst_super_sleuth", spa_id: 0x56, name: "Super Sleuth", desc: "Found the final clue unraveling the mystery, alone or with another ODST.", g: 10, cat: "campaign" },
    { key: "odst_wraith_killer", spa_id: 0x57, name: "Wraith Killer", desc: "Killed all Wraiths in Uplift Reserve.", g: 5, cat: "campaign" },
    { key: "odst_both_tubes", spa_id: 0x58, name: "Both Tubes", desc: "Got 10 Rocket kills on Kizingo Boulevard.", g: 5, cat: "campaign" },
    { key: "odst_laser_blaster", spa_id: 0x59, name: "Laser Blaster", desc: "Got 10 Spartan Laser kills on ONI Alpha Site.", g: 5, cat: "campaign" },
    { key: "odst_dome_inspector", spa_id: 0x5A, name: "Dome Inspector", desc: "Got 15 headshot kills on NMPD HQ.", g: 5, cat: "campaign" },
    { key: "odst_i_like_fire", spa_id: 0x5B, name: "I Like Fire", desc: "Killed 10 enemies with the Flamethrower on Data Hive.", g: 5, cat: "campaign" },
    { key: "odst_good_samaritan", spa_id: 0x5C, name: "Good Samaritan", desc: "Killed no Engineers in the city at night during entire campaign, alone or with another ODST.", g: 20, cat: "campaign" },
    { key: "odst_naughty", spa_id: 0x5D, name: "Naughty Naughty", desc: "Killed 10 Engineers in the city at night, alone or with another ODST.", g: 5, cat: "campaign" },
    { key: "odst_listener", spa_id: 0x5E, name: "Listener", desc: "Found the first Audio Log.", g: 5, cat: "campaign" },
    { key: "odst_tuned_in", spa_id: 0x5F, name: "Tuned In", desc: "Found 3 Audio Logs, alone or with another ODST.", g: 15, cat: "campaign" },
    { key: "odst_all_ears", spa_id: 0x60, name: "All Ears", desc: "Found 15 Audio Logs, alone or with another ODST.", g: 30, cat: "campaign" },
    { key: "odst_audiophile", spa_id: 0x61, name: "Audiophile", desc: "Found all Audio Logs, alone or with another ODST.", g: 75, cat: "campaign" },
    { key: "odst_be_like_marty", spa_id: 0x62, name: "Be Like Marty", desc: "In Firefight, finished a full round without killing a single enemy.", g: 10, cat: "firefight" },
    { key: "odst_ff_crater", spa_id: 0x63, name: "Firefight: Crater", desc: "Scored over 200,000 points in Firefight on Crater.", g: 10, cat: "firefight" },
    { key: "odst_ff_lost", spa_id: 0x64, name: "Firefight: Lost Platoon", desc: "Scored over 200,000 points in Firefight on Lost Platoon.", g: 10, cat: "firefight" },
    { key: "odst_ff_rally", spa_id: 0x65, name: "Firefight: Rally Point", desc: "Scored over 200,000 points in Firefight on Rally Point.", g: 10, cat: "firefight" },
    { key: "odst_ff_security", spa_id: 0x66, name: "Firefight: Security Zone", desc: "Scored over 200,000 points in Firefight on Security Zone.", g: 10, cat: "firefight" },
    { key: "odst_ff_alpha", spa_id: 0x67, name: "Firefight: Alpha Site", desc: "Scored over 200,000 points in Firefight on Alpha Site.", g: 10, cat: "firefight" },
    { key: "odst_ff_windward", spa_id: 0x68, name: "Firefight: Windward", desc: "Scored over 200,000 points in Firefight on Windward.", g: 10, cat: "firefight" },
    { key: "odst_ff_chasm", spa_id: 0x69, name: "Firefight: Chasm Ten", desc: "Scored over 200,000 points in Firefight on Chasm Ten.", g: 10, cat: "firefight" },
    { key: "odst_ff_last_exit", spa_id: 0x6A, name: "Firefight: Last Exit", desc: "Scored over 200,000 points in Firefight on Last Exit.", g: 10, cat: "firefight" },
    { key: "odst_vid_classic", spa_id: 0x6B, name: "Vidmaster Challenge: Classic", desc: "Finished any level solo on Legendary, on LIVE, with no shots fired or grenades thrown.", g: 25, cat: "vidmaster" },
    { key: "odst_vid_endure", spa_id: 0x6C, name: "Vidmaster Challenge: Endure", desc: "In Firefight, on any mission, passed the 4th Set on 4-player Heroic LIVE co-op.", g: 25, cat: "vidmaster" },
    { key: "odst_vid_deja_vu", spa_id: 0x6D, name: "Vidmaster Challenge: Déjà Vu", desc: "Completed Highway on 4-player Legendary LIVE co-op, with Iron, and no 'Hog or Scorpion.", g: 25, cat: "vidmaster" }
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

// Xbox 360 SPA achievement ID -> canonical catalog key map
export const SPA_ID_TO_ACH_KEY = Object.fromEntries(
  Object.entries(MCC_ACHIEVEMENT_DEFS).map(([gid, defs]) => [
    gid,
    Object.fromEntries(defs.filter((d) => Number.isInteger(d.spa_id)).map((d) => [d.spa_id, d.key]))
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
