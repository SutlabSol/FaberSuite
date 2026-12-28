/**
 * Safe DOM-only Theater Clips & Replays browser for halostats.cc.
 * Strictly uses createElement + textContent (zero innerHTML on untrusted data).
 */
(function () {
  let activeGame = "all";

  function el(tag, className, text) {
    const node = document.createElement(tag);
    if (className) node.className = className;
    if (text !== undefined && text !== null) node.textContent = String(text);
    return node;
  }

  function getAuthToken() {
    try {
      return localStorage.getItem("faber_session_token") || localStorage.getItem("faberlive_token") || "";
    } catch (_) {
      return "";
    }
  }

  async function loadClips() {
    const grid = document.getElementById("clipsGrid");
    const countTag = document.getElementById("clipsCountTag");
    const r2Note = document.getElementById("clipsR2Note");
    if (!grid) return;

    const qs = new URLSearchParams({ sort: "newest" });
    if (activeGame && activeGame !== "all") qs.set("game_id", activeGame);

    try {
      const resp = await fetch(`/api/clips?${qs.toString()}`);
      const data = await resp.json();
      grid.replaceChildren();

      if (r2Note) {
        r2Note.textContent = data.r2_enabled
          ? "MP4 video streaming (<= 50 MB) and telemetry downloads are live. Native binary films and retail maps are blocked."
          : "Telemetry (.ftheater) and camera edit (.ftproj) sharing is live. MP4 video uploads unlock once R2 storage is enabled.";
      }

      const clips = Array.isArray(data.clips) ? data.clips : [];
      if (countTag) countTag.textContent = `${clips.length} CLIPS`;

      if (clips.length === 0) {
        grid.appendChild(el("div", "muted", "No theater clips published yet for this filter. Publish directly from FaberTheater!"));
        return;
      }

      for (const c of clips) {
        const card = el("article", "fileshare-card");
        if (c.media && c.media.mp4_url) {
          const vid = document.createElement("video");
          vid.controls = true;
          vid.preload = "metadata";
          vid.src = c.media.mp4_url;
          vid.style.width = "100%";
          vid.style.borderRadius = "8px";
          card.appendChild(vid);
        } else if (c.media && c.media.thumb_url) {
          const img = document.createElement("img");
          img.src = c.media.thumb_url;
          img.alt = c.title || "Clip thumbnail";
          img.style.width = "100%";
          img.style.borderRadius = "8px";
          card.appendChild(img);
        }

        const body = el("div", "fileshare-meta");
        body.appendChild(el("div", "fileshare-title", c.title || "Untitled Clip"));
        body.appendChild(el("div", "muted", `${c.author_name || "Spartan"} • ${c.game_id} • ${c.map_file}`));

        const row = el("div", "");
        row.style.display = "flex";
        row.style.gap = "8px";
        row.style.flexWrap = "wrap";
        row.style.marginTop = "8px";

        const likeBtn = el("button", "btn-ghost", `Like (${c.like_count || 0})`);
        likeBtn.type = "button";
        likeBtn.addEventListener("click", async () => {
          const tok = getAuthToken();
          if (!tok) return;
          const r = await fetch(`/api/clips/${encodeURIComponent(c.clip_id)}`, {
            method: "POST",
            headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
            body: JSON.stringify({ action: "like" })
          });
          if (r.ok) {
            const j = await r.json();
            likeBtn.textContent = `Like (${j.like_count || 0})`;
          }
        });
        row.appendChild(likeBtn);

        if (c.media && c.media.telemetry_url) {
          const dl = el("a", "btn-ghost", "Telemetry");
          dl.href = c.media.telemetry_url;
          row.appendChild(dl);
        }

        const repBtn = el("button", "btn-ghost", "Report");
        repBtn.type = "button";
        repBtn.addEventListener("click", async () => {
          const tok = getAuthToken();
          if (!tok) return;
          await fetch(`/api/clips/${encodeURIComponent(c.clip_id)}`, {
            method: "POST",
            headers: { "Content-Type": "application/json", Authorization: `Bearer ${tok}` },
            body: JSON.stringify({ action: "report", category: "inappropriate_content", details: "Flagged on halostats.cc" })
          });
          repBtn.textContent = "Reported";
          repBtn.disabled = true;
        });
        row.appendChild(repBtn);

        body.appendChild(row);
        card.appendChild(body);
        grid.appendChild(card);
      }
    } catch (_) {
      grid.replaceChildren(el("div", "muted", "Unable to load theater clips right now."));
    }
  }

  document.addEventListener("DOMContentLoaded", () => {
    const refreshBtn = document.getElementById("refreshClipsBtn");
    if (refreshBtn) refreshBtn.addEventListener("click", loadClips);

    const bar = document.getElementById("clipsFilterBar");
    if (bar) {
      bar.querySelectorAll("[data-clipgame]").forEach((btn) => {
        btn.addEventListener("click", () => {
          bar.querySelectorAll("[data-clipgame]").forEach((b) => b.classList.remove("active"));
          btn.classList.add("active");
          activeGame = btn.getAttribute("data-clipgame") || "all";
          loadClips();
        });
      });
    }

    document.querySelectorAll('[data-view="fileshare"]').forEach((nav) => {
      nav.addEventListener("click", loadClips);
    });
  });
})();
