import test from "node:test";
import assert from "node:assert/strict";
import {
  computeCeRank,
  computeH2Rank,
  computeH3Rank,
  computeOdstRank,
  computeReachRank,
  computeUnifiedServiceRank,
  computePlayerRankProfile
} from "../functions/_lib/ranks.js";

test("CE rank tiers clamp cleanly and progress monotonically", () => {
  const r0 = computeCeRank(-10, -5);
  assert.equal(r0.rank_title, "Recruit");
  assert.equal(r0.level, 1);
  assert.equal(r0.xp, 0);
  const rMid = computeCeRank(3600, 120);
  assert.equal(rMid.rank_title, "Captain");
  assert.equal(rMid.emblem_path, "assets/ranks/ce/ce_6.png");
  const rMax = computeCeRank(999999, 500);
  assert.equal(rMax.rank_title, "Fleet Admiral");
  assert.equal(rMax.progress, 1);
});

test("Halo 2 skill badges clamp strictly to 1..50", () => {
  assert.equal(computeH2Rank(0, 0).level, 1);
  const h38 = computeH2Rank(38, 41);
  assert.equal(h38.rank_title, "Level 38");
  assert.equal(h38.highest_skill, 41);
  assert.equal(h38.emblem_path, "assets/ranks/h2/h2_38.png");
  const h50 = computeH2Rank(99, 99);
  assert.equal(h50.level, 50);
  assert.equal(h50.tier, "Level 50");
});

test("Halo 3 rank covers Recruit, Brigadier Grade 2, and General", () => {
  assert.equal(computeH3Rank(1, 0).rank_title, "Recruit");
  assert.equal(computeH3Rank(45, 1240).rank_title, "Brigadier Grade 2");
  assert.equal(computeH3Rank(50, 2500).rank_title, "General");
});

test("ODST VISR Firefight tiers account for score and Vidmasters", () => {
  assert.equal(computeOdstRank(0, 0).rank_title, "Rookie");
  assert.equal(computeOdstRank(1400000, 2).rank_title, "Recon Tier 4");
  assert.equal(computeOdstRank(100000, 7).rank_title, "Endure Legend");
});

test("Reach cR ranks cover Recruit through Inheritor", () => {
  assert.equal(computeReachRank(0).rank_title, "Recruit");
  assert.equal(computeReachRank(485000).rank_title, "Captain");
  assert.equal(computeReachRank(25000000).rank_title, "Inheritor");
});

test("Unified Service Rank and MW3-style Legacy Rank Ribbon build cleanly", () => {
  const u = computeUnifiedServiceRank(49200, 40);
  assert.ok(u.sr >= 40 && u.sr <= 152);
  assert.equal(u.title, "Commander");
  assert.ok(u.credits_earned > 0);

  const prof = computePlayerRankProfile(
    { career_xp: 49200, ranked_wins: 285, total_matches: 420, h2_skill: 38, h2_highest_skill: 41, h3_skill: 45, h3_exp: 1240 },
    { vidmasters_done: 4, games: { faberce: { ach_unlocked: 42 } } }
  );
  assert.equal(prof.legacy_ribbon.length, 5);
  assert.deepEqual(
    prof.legacy_ribbon.map((r) => r.short_label),
    ["CE", "H2", "H3", "ODST", "REACH"]
  );
  assert.equal(prof.per_game_ranks.h2.short_rank, "38");
  assert.equal(prof.per_game_ranks.h3.short_rank, "Brigadier G2");
});
