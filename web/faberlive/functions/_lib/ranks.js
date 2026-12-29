/**
 * Deterministic per-game native rank & Unified FaberOnline Service Rank helpers.
 * Mirrors port/fabersuite/fs_backend_api.c exactly.
 */

const CE_THRESHOLDS = [0, 150, 400, 800, 1400, 2200, 3200, 4600, 6400, 8600, 11500, 15000];
const CE_NAMES = [
  "Recruit", "Private", "Corporal", "Sergeant", "Staff Sgt", "Lieutenant",
  "Captain", "Major", "Commander", "Colonel", "Brigadier", "Fleet Admiral"
];

const REACH_THRESHOLDS = [0, 7500, 20000, 45000, 120000, 300000, 600000, 1200000, 2400000, 20000000];
const REACH_NAMES = [
  "Recruit", "Private", "Corporal", "Sergeant", "Warrant Officer",
  "Captain", "Lt. Colonel", "Commander", "General", "Inheritor"
];

function clamp01(v) {
  if (!Number.isFinite(v) || v < 0) return 0;
  if (v > 1) return 1;
  return v;
}

export function computeCeRank(xp = 0, wins = 0) {
  const safeXp = Math.max(0, Math.floor(Number(xp) || 0));
  const safeWins = Math.max(0, Math.floor(Number(wins) || 0));
  let tier = 0;
  for (let i = 0; i < CE_THRESHOLDS.length; i += 1) {
    if (safeXp >= CE_THRESHOLDS[i]) tier = i;
  }
  const baseXp = CE_THRESHOLDS[tier];
  const nextXp = tier < 11 ? CE_THRESHOLDS[tier + 1] : baseXp + 5000;
  return {
    game_id: "ce",
    rank_slug: `ce_t${tier}`,
    rank_title: CE_NAMES[tier],
    short_rank: CE_NAMES[tier],
    next_rank_title: tier < 11 ? CE_NAMES[tier + 1] : "Max Rank",
    level: tier + 1,
    xp: safeXp,
    wins: safeWins,
    progress: tier < 11 ? clamp01((safeXp - baseXp) / (nextXp - baseXp)) : 1,
    emblem_path: `assets/ranks/ce/ce_${tier}.png`
  };
}

export function computeH2Rank(skill = 1, highestSkill = 1) {
  const s = Math.max(1, Math.min(50, Math.floor(Number(skill) || 1)));
  const hi = Math.max(s, Math.min(50, Math.floor(Number(highestSkill) || s)));
  const tier = s >= 50 ? "Level 50" : (s >= 44 ? "Iconic" : "Skill");
  return {
    game_id: "h2",
    rank_slug: `h2_${String(s).padStart(2, "0")}`,
    rank_title: `Level ${s}`,
    short_rank: String(s),
    next_rank_title: s < 50 ? `Level ${s + 1}` : "Max Skill",
    level: s,
    highest_skill: hi,
    tier,
    progress: clamp01(s / 50),
    emblem_path: `assets/ranks/h2/h2_${String(s).padStart(2, "0")}.png`
  };
}

export function computeH3Rank(skill = 1, exp = 0) {
  const s = Math.max(1, Math.min(50, Math.floor(Number(skill) || 1)));
  const e = Math.max(0, Math.floor(Number(exp) || 0));
  let rankTitle = "Recruit";
  let shortRank = "Recruit";
  let nextRankTitle = "Apprentice";
  let sprite = "h3_0";
  let progress = clamp01(e / 100);

  if (s >= 50 && e >= 1000) {
    rankTitle = "General"; shortRank = "General"; nextRankTitle = "5-Star"; sprite = "h3_6"; progress = 1;
  } else if (s >= 45 && e >= 500) {
    rankTitle = "Brigadier Grade 2"; shortRank = "Brigadier G2"; nextRankTitle = "General"; sprite = "h3_5"; progress = 0.72;
  } else if (s >= 40) {
    rankTitle = "Colonel"; shortRank = "Colonel"; nextRankTitle = "Brigadier"; sprite = "h3_4"; progress = 0.55;
  } else if (s >= 30) {
    rankTitle = "Commander"; shortRank = "Commander"; nextRankTitle = "Colonel"; sprite = "h3_3"; progress = 0.45;
  } else if (s >= 20) {
    rankTitle = "Major"; shortRank = "Major"; nextRankTitle = "Commander"; sprite = "h3_2"; progress = 0.40;
  } else if (s >= 10) {
    rankTitle = "Sergeant"; shortRank = "Sergeant"; nextRankTitle = "Major"; sprite = "h3_1"; progress = 0.35;
  }

  return {
    game_id: "h3",
    rank_slug: sprite,
    rank_title: rankTitle,
    short_rank: shortRank,
    next_rank_title: nextRankTitle,
    skill: s,
    exp: e,
    progress,
    emblem_path: `assets/ranks/h3/${sprite}.png`
  };
}

export function computeOdstRank(ffHighScore = 0, vidmasters = 0) {
  const score = Math.max(0, Math.floor(Number(ffHighScore) || 0));
  const vid = Math.max(0, Math.floor(Number(vidmasters) || 0));
  let tier = 1;
  let rankTitle = "Rookie";
  let shortRank = "Tier 1";
  let nextRankTitle = "Recon Tier 2";
  let progress = clamp01(score / 200000);

  if (score >= 2000000 || vid >= 7) {
    tier = 5; rankTitle = "Endure Legend"; shortRank = "Legend"; nextRankTitle = "Max Tier"; progress = 1;
  } else if (score >= 1000000 || vid >= 4) {
    tier = 4; rankTitle = "Recon Tier 4"; shortRank = "Tier 4"; nextRankTitle = "Endure Legend"; progress = 0.78;
  } else if (score >= 500000) {
    tier = 3; rankTitle = "Recon Tier 3"; shortRank = "Tier 3"; nextRankTitle = "Recon Tier 4"; progress = 0.56;
  } else if (score >= 200000) {
    tier = 2; rankTitle = "Recon Tier 2"; shortRank = "Tier 2"; nextRankTitle = "Recon Tier 3"; progress = 0.35;
  }

  return {
    game_id: "odst",
    rank_slug: `odst_${tier}`,
    rank_title: rankTitle,
    short_rank: shortRank,
    next_rank_title: nextRankTitle,
    tier,
    ff_high_score: score,
    vidmasters: vid,
    progress,
    emblem_path: `assets/ranks/odst/odst_${tier}.png`
  };
}

export function computeReachRank(crTotal = 0) {
  const cr = Math.max(0, Math.floor(Number(crTotal) || 0));
  let tier = 0;
  for (let i = 0; i < REACH_THRESHOLDS.length; i += 1) {
    if (cr >= REACH_THRESHOLDS[i]) tier = i;
  }
  const baseCr = REACH_THRESHOLDS[tier];
  const nextCr = tier < 9 ? REACH_THRESHOLDS[tier + 1] : baseCr;
  return {
    game_id: "reach",
    rank_slug: `reach_${tier}`,
    rank_title: REACH_NAMES[tier],
    short_rank: REACH_NAMES[tier],
    next_rank_title: tier < 9 ? REACH_NAMES[tier + 1] : "Max Rank",
    level: tier + 1,
    cr,
    progress: tier < 9 ? clamp01((cr - baseCr) / (nextCr - baseCr)) : 1,
    emblem_path: `assets/ranks/reach/reach_${tier}.png`
  };
}

export function computeUnifiedServiceRank(totalXp = 0, totalAch = 0) {
  const xp = Math.max(0, Math.floor(Number(totalXp) || 0));
  const ach = Math.max(0, Math.floor(Number(totalAch) || 0));
  const combined = xp + ach * 250;
  const sr = Math.min(152, 1 + Math.floor(combined / 1200));
  const baseXp = (sr - 1) * 1200;
  const nextXp = sr * 1200;
  let title = "Spartan Recruit";
  if (sr >= 100) title = "Legend";
  else if (sr >= 70) title = "Colonel";
  else if (sr >= 40) title = "Commander";
  else if (sr >= 25) title = "Captain";
  else if (sr >= 10) title = "Lieutenant";
  return {
    sr,
    title,
    xp: combined - baseXp,
    xp_next: nextXp - baseXp,
    progress: clamp01((combined - baseXp) / (nextXp - baseXp)),
    credits_earned: sr * 100 + ach * 15
  };
}

export function computePlayerRankProfile(stats = {}, hubs = {}) {
  const wins = Number(stats.ranked_wins || stats.wins || 0);
  const matches = Number(stats.total_matches || stats.matches || 0);
  const careerXp = Number(stats.career_xp || 0);
  const vidmasters = Number(hubs.vidmasters_done || 0);
  const gamesMap = hubs.games && typeof hubs.games === "object" ? hubs.games : {};
  const ceAch = Number(gamesMap.faberce?.ach_unlocked || stats.ach_ce || 0);
  const h2Ach = Number(gamesMap.faberh2?.ach_unlocked || stats.ach_h2 || 0);
  const h3Ach = Number(gamesMap.faberh3?.ach_unlocked || stats.ach_h3 || 0);
  const odAch = Number(gamesMap.faberodst?.ach_unlocked || stats.ach_odst || 0);
  const hrAch = Number(gamesMap.faberhr?.ach_unlocked || stats.ach_reach || 0);
  const totalAch = ceAch + h2Ach + h3Ach + odAch + hrAch + Number(stats.achievements_unlocked || 0);

  const per_game_ranks = {
    ce: computeCeRank(stats.ce_xp ?? careerXp, wins),
    h2: computeH2Rank(stats.h2_skill ?? (1 + Math.floor(matches / 15)), stats.h2_highest_skill ?? (1 + Math.floor(matches / 12))),
    h3: computeH3Rank(stats.h3_skill ?? (1 + Math.floor(wins / 6)), stats.h3_exp ?? Math.floor(careerXp / 40)),
    odst: computeOdstRank(stats.odst_ff_high_score ?? careerXp * 25, vidmasters),
    reach: computeReachRank(stats.reach_cr ?? careerXp * 10)
  };

  const unified_rank = computeUnifiedServiceRank(careerXp, totalAch);
  const legacy_ribbon = [
    { game_id: "ce", short_label: "CE", rank_label: per_game_ranks.ce.short_rank, emblem_path: per_game_ranks.ce.emblem_path },
    { game_id: "h2", short_label: "H2", rank_label: per_game_ranks.h2.short_rank, emblem_path: per_game_ranks.h2.emblem_path },
    { game_id: "h3", short_label: "H3", rank_label: per_game_ranks.h3.short_rank, emblem_path: per_game_ranks.h3.emblem_path },
    { game_id: "odst", short_label: "ODST", rank_label: per_game_ranks.odst.short_rank, emblem_path: per_game_ranks.odst.emblem_path },
    { game_id: "reach", short_label: "REACH", rank_label: per_game_ranks.reach.short_rank, emblem_path: per_game_ranks.reach.emblem_path }
  ];

  return { unified_rank, per_game_ranks, legacy_ribbon };
}
