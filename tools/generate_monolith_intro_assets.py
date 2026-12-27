#!/usr/bin/env python3
"""Generate final v5 early-2005 Xbox 360-style pearl-silver & emerald studio intro assets.

100% mathematical / procedural NumPy + PIL pipeline (zero AI-generated bitmaps):
  - intro_studio_bg.jpg    (1920x1080) Bright pearl-white & cool brushed-silver cyclorama studio
  - intro_sphere_pure.png  (640x640)   2x-SSAA spotless silky-smooth rounded chrome sphere
  - intro_morph_atlas.png  (2000x2000) 5x5 grid (25x 400x400, 2x-SSAA) twisting emerald carve morph
  - intro_emblem.png       (1024x1024) 2x-SSAA (2048->1024) final locked FaberOnline sphere-hex medallion
  - intro_wordmark.png     (1600x320)  2x-SSAA clean architectural horizontal FABERONLINE lockup
"""

from __future__ import annotations

import math
import time
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "port" / "fabersuite" / "art"
FONT_BOLD = ROOT / "port" / "assets" / "fonts" / "Overpass-900.ttf"
FONT_MED = ROOT / "port" / "assets" / "fonts" / "Overpass-750.ttf"

OBSOLETE_FILES = (
    "intro_monolith_bg.jpg",
    "intro_icon.png",
    "intro_orb_cyan.png",
    "intro_orb_gold.png",
    "intro_orb_sapphire.png",
    "intro_orb_teal.png",
    "intro_matcap_silver.png",
    "intro_matcap_emerald.png",
)

R_SPHERE = 0.64
R_MAJ = 0.865
RING_ROLL_DEG = -24.0
RING_PITCH_DEG = -66.0

MORPH_T0 = 0.65
MORPH_T1 = 2.26
MORPH_COLS = 5
MORPH_ROWS = 5
MORPH_CELL = 400


def clamp01(x: np.ndarray | float) -> np.ndarray:
    return np.clip(x, 0.0, 1.0)


def clampf(v: float, lo: float = 0.0, hi: float = 1.0) -> float:
    return lo if v < lo else (hi if v > hi else v)


def smoothstep(e0: float | np.ndarray, e1: float | np.ndarray, x: np.ndarray) -> np.ndarray:
    denom = np.asarray(e1 - e0, dtype=np.float32)
    safe = np.where(np.abs(denom) < 1e-6, 1e-6, denom)
    t = np.clip((x - e0) / safe, 0.0, 1.0)
    res = t * t * (3.0 - 2.0 * t)
    return np.where(np.abs(denom) < 1e-6, (x >= e1).astype(np.float32), res).astype(np.float32)


def mix(a, b, t):
    tt = np.asarray(t, dtype=np.float32)
    if tt.ndim == 2:
        tt = tt[..., None]
    aa = np.asarray(a, dtype=np.float32)
    bb = np.asarray(b, dtype=np.float32)
    return aa + (bb - aa) * tt


def ease_out_cubic(x: float) -> float:
    u = 1.0 - clampf(x)
    return 1.0 - u * u * u


def ease_in_out_cubic(x: float) -> float:
    u = clampf(x)
    if u < 0.5:
        return 4.0 * u * u * u
    k = -2.0 * u + 2.0
    return 1.0 - (k * k * k) * 0.5


def ease_out_back(x: float) -> float:
    u = clampf(x)
    c1 = 1.45
    c3 = c1 + 1.0
    m = u - 1.0
    return 1.0 + c3 * m * m * m + c1 * m * m


def inv_lerp(a: float, b: float, v: float) -> float:
    if b - a <= 1e-6:
        return 1.0 if v >= b else 0.0
    return clampf((v - a) / (b - a))


def rot_x(a: float) -> np.ndarray:
    c, s = math.cos(a), math.sin(a)
    return np.array([[1.0, 0.0, 0.0], [0.0, c, -s], [0.0, s, c]], dtype=np.float32)


def rot_y(a: float) -> np.ndarray:
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, 0.0, s], [0.0, 1.0, 0.0], [-s, 0.0, c]], dtype=np.float32)


def rot_z(a: float) -> np.ndarray:
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, -s, 0.0], [s, c, 0.0], [0.0, 0.0, 1.0]], dtype=np.float32)


RING_ROT = rot_z(math.radians(RING_ROLL_DEG)) @ rot_x(math.radians(RING_PITCH_DEG))


def eval_studio_silver(nx: np.ndarray, ny: np.ndarray, nz: np.ndarray, rough: float = 0.0, rim_contrast: float = 1.0) -> np.ndarray:
    """Silky-smooth spherical photography-studio chrome/platinum shader (zero horizontal bands/lines)."""
    rx = 2.0 * nz * nx
    ry = 2.0 * nz * ny
    rz = 2.0 * nz * nz - 1.0
    rlen = np.sqrt(rx * rx + ry * ry + rz * rz) + 1e-6
    rx /= rlen
    ry /= rlen
    rz /= rlen

    lx, ly, lz = -0.18, 0.42, 0.89
    l_len = math.sqrt(lx * lx + ly * ly + lz * lz)
    lx /= l_len; ly /= l_len; lz /= l_len

    s1x, s1y, s1z = -0.22, 0.52, 0.82
    s1_len = math.sqrt(s1x * s1x + s1y * s1y + s1z * s1z)
    s1x /= s1_len; s1y /= s1_len; s1z /= s1_len

    s2x, s2y, s2z = 0.42, 0.46, 0.78
    s2_len = math.sqrt(s2x * s2x + s2y * s2y + s2z * s2z)
    s2x /= s2_len; s2y /= s2_len; s2z /= s2_len

    n_dot_l = clamp01(nx * lx + ny * ly + nz * lz)
    col_shadow = np.array([0.52, 0.59, 0.66], dtype=np.float32)
    col_mid = np.array([0.78, 0.83, 0.88], dtype=np.float32)
    col_bright = np.array([0.96, 0.98, 0.995], dtype=np.float32)

    col = mix(col_shadow, col_mid, smoothstep(0.05, 0.65, n_dot_l))
    col = mix(col, col_bright, smoothstep(0.50, 0.98, n_dot_l))

    # Broad, silky curved cyclorama wrap (curves organically with sphere)
    ry_curve = ry + 0.36 * (rx * rx) - 0.14 * (1.0 - nz)
    wrap_sigma = 0.30 + rough
    wrap_w = np.exp(-((ry_curve + 0.04) / wrap_sigma) ** 2) * 0.40
    col = mix(col, np.array([0.21, 0.26, 0.32], dtype=np.float32), wrap_w)

    bounce_lo = smoothstep(0.05, -0.78, ny) * smoothstep(0.02, 0.85, nz)
    col = mix(col, np.array([0.84, 0.88, 0.92], dtype=np.float32), bounce_lo * 0.42)

    r_dot_s1 = clamp01(rx * s1x + ry * s1y + rz * s1z)
    r_dot_s2 = clamp01(rx * s2x + ry * s2y + rz * s2z)
    p1 = 3.2 + (1.0 - clampf(rough / 0.14)) * 12.0
    p2 = 4.5 + (1.0 - clampf(rough / 0.14)) * 16.0
    col = mix(col, np.array([1.0, 1.0, 1.0], dtype=np.float32), np.power(r_dot_s1, p1) * 0.78)
    col = mix(col, np.array([0.97, 0.99, 1.0], dtype=np.float32), np.power(r_dot_s2, p2) * 0.48)

    if rim_contrast <= 0.0:
        spec_sharp = np.power(r_dot_s1, 34.0) * 0.55 + np.power(r_dot_s2, 42.0) * 0.30
        col = mix(col, np.array([1.0, 1.0, 1.0], dtype=np.float32), clamp01(spec_sharp))
    else:
        rim_wrap = smoothstep(0.56, 0.04, nz) * rim_contrast
        col = mix(col, np.array([0.285, 0.345, 0.41], dtype=np.float32), rim_wrap * 0.62)
        edge_hi = np.exp(-((nz - 0.035) / 0.055) ** 2) * rim_contrast
        col = mix(col, np.array([0.95, 0.975, 1.0], dtype=np.float32), edge_hi * 0.26)

    em_r = np.power(clamp01(1.0 - nz), 1.55) * np.exp(-(((nx - 0.62) / 0.58) ** 2 + ((ny + 0.34) / 0.62) ** 2))
    col = mix(col, np.array([0.11, 0.74, 0.33], dtype=np.float32), em_r * 0.26)
    em_l = np.power(clamp01(1.0 - nz), 1.95) * np.exp(-(((nx + 0.68) / 0.54) ** 2 + ((ny + 0.12) / 0.64) ** 2))
    col = mix(col, np.array([0.14, 0.80, 0.36], dtype=np.float32), em_l * 0.14)

    return clamp01(col)


def eval_emerald_glass(nx: np.ndarray, ny: np.ndarray, nz: np.ndarray) -> np.ndarray:
    """Translucent glossy Xbox 360 emerald-crystal acrylic shading."""
    rx = 2.0 * nz * nx
    ry = 2.0 * nz * ny
    rz = 2.0 * nz * nz - 1.0
    rlen = np.sqrt(rx * rx + ry * ry + rz * rz) + 1e-6
    rx /= rlen
    ry /= rlen
    rz /= rlen

    deep_em = np.array([0.032, 0.42, 0.16], dtype=np.float32)
    rich_em = np.array([0.10, 0.78, 0.32], dtype=np.float32)
    lime_edge = np.array([0.56, 0.98, 0.48], dtype=np.float32)
    white_hi = np.array([0.97, 1.0, 0.98], dtype=np.float32)

    edge = np.power(clamp01(1.0 - nz), 1.40)
    col = mix(deep_em, rich_em, clamp01(0.30 + 0.62 * edge + 0.20 * ry))
    col = mix(col, lime_edge, np.power(clamp01(1.0 - nz), 2.25) * 0.86)
    col = col * (1.0 - 0.30 * np.exp(-((ry - 0.02) / 0.11) ** 2)[..., None])

    caustic = np.exp(-((nx + 0.22) ** 2 + (ny + 0.38) ** 2) / 0.22)
    col = col + caustic[..., None] * np.array([0.14, 0.38, 0.12], dtype=np.float32)

    softbox = np.exp(-((rx + 0.34) / 0.44) ** 2 - ((ry - 0.56) / 0.12) ** 2) * smoothstep(-0.2, 0.5, rz)
    col = mix(col, white_hi, softbox * 0.92)

    hx, hy = 0.28, 0.50
    hz = math.sqrt(max(0.0, 1.0 - hx * hx - hy * hy))
    spec = np.power(clamp01(-nx * hx + ny * hy + nz * hz), 54.0)
    col = mix(col, white_hi, spec * 0.95)

    rim2 = np.exp(-((ry + 0.54) / 0.16) ** 2) * np.power(clamp01(1.0 - nz), 1.8)
    col = mix(col, np.array([0.78, 1.0, 0.82], dtype=np.float32), rim2 * 0.50)
    return clamp01(col)


def sd_polygon_2d(px: np.ndarray, py: np.ndarray, verts: list[tuple[float, float]]) -> np.ndarray:
    n = len(verts)
    vx0, vy0 = verts[0]
    d = (px - vx0) ** 2 + (py - vy0) ** 2
    s = np.ones_like(px, dtype=np.float32)
    for i in range(n):
        j = (i - 1) % n
        xi, yi = verts[i]
        xj, yj = verts[j]
        ex, ey = xj - xi, yj - yi
        wx, wy = px - xi, py - yi
        denom = max(ex * ex + ey * ey, 1e-12)
        t = np.clip((wx * ex + wy * ey) / denom, 0.0, 1.0)
        bx, by = wx - ex * t, wy - ey * t
        d = np.minimum(d, bx * bx + by * by)
        c1 = py >= yi
        c2 = py < yj
        c3 = ex * wy > ey * wx
        cond = (c1 & c2 & c3) | ((~c1) & (~c2) & (~c3))
        s = np.where(cond, -s, s)
    return s * np.sqrt(d)


def sd_pointy_hex(px: np.ndarray, py: np.ndarray, r: float, fillet: float = 0.0) -> np.ndarray:
    verts = [(math.cos(math.radians(90.0 + k * 60.0)) * (r - fillet),
              math.sin(math.radians(90.0 + k * 60.0)) * (r - fillet)) for k in range(6)]
    return sd_polygon_2d(px, py, verts) - fillet


def sd_faber_f(px: np.ndarray, py: np.ndarray, scale: float, fillet: float = 0.007) -> np.ndarray:
    x = px / scale
    y = py / scale
    verts = [
        (-0.40, 0.90),
        (0.68, 0.90),
        (0.49, 0.515),
        (-0.175, 0.515),
        (-0.175, 0.145),
        (0.455, 0.145),
        (0.30, -0.215),
        (-0.175, -0.215),
        (-0.175, -0.665),
        (-0.615, -0.905),
        (-0.615, 0.655),
    ]
    return sd_polygon_2d(x, y, verts) * scale - fillet


def smooth_normal_from_sdf(d: np.ndarray, px_step: float, slope: float = 1.0) -> tuple[np.ndarray, np.ndarray]:
    gx = np.zeros_like(d)
    gy = np.zeros_like(d)
    gx[:, 1:-1] = (d[:, 2:] - d[:, :-2]) / (2.0 * px_step)
    gy[1:-1, :] = -(d[2:, :] - d[:-2, :]) / (2.0 * px_step)
    gl = np.maximum(np.sqrt(gx * gx + gy * gy), 1e-6)
    return (gx / gl) * slope, (gy / gl) * slope


def trace_ring_aa(
    px: np.ndarray,
    py: np.ndarray,
    px_step: float,
    rot: np.ndarray,
    r_maj: float = R_MAJ,
    w_plane: float = 0.048,
    h_vert: float = 0.032,
    alpha_scale: float = 1.0,
) -> tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """Sphere-traced sculpted elliptical blade-torus with analytical sub-pixel AA coverage."""
    H, W = px.shape
    inv_rot = rot.T.astype(np.float32)
    z_start, z_end = 1.5, -1.5
    max_t = z_start - z_end
    bound = r_maj + w_plane * 1.6 + 0.08
    active = (px * px + py * py) <= bound * bound

    cov = np.zeros((H, W), dtype=np.float32)
    hit_z = np.full((H, W), -9.0, dtype=np.float32)
    nx_o = np.zeros((H, W), dtype=np.float32)
    ny_o = np.zeros((H, W), dtype=np.float32)
    nz_o = np.ones((H, W), dtype=np.float32)
    front_o = np.zeros((H, W), dtype=np.float32)

    idx = np.nonzero(active)
    if idx[0].size == 0:
        return cov, hit_z, nx_o, ny_o, nz_o, front_o

    ax = px[idx]
    ay = py[idx]
    t = np.zeros_like(ax)
    best_d = np.full_like(ax, 9.0)
    best_t = np.zeros_like(ax)

    ldx, ldy, ldz = -inv_rot[0, 2], -inv_rot[1, 2], -inv_rot[2, 2]
    ox0 = inv_rot[0, 0] * ax + inv_rot[0, 1] * ay + inv_rot[0, 2] * z_start
    oy0 = inv_rot[1, 0] * ax + inv_rot[1, 1] * ay + inv_rot[1, 2] * z_start
    oz0 = inv_rot[2, 0] * ax + inv_rot[2, 1] * ay + inv_rot[2, 2] * z_start

    alive = np.ones(ax.shape, dtype=bool)
    hit_flag = np.zeros(ax.shape, dtype=bool)
    r_min = min(w_plane, h_vert)

    def eval_ellip_d(lx, ly, lz, vz):
        qr = np.sqrt(lx * lx + ly * ly)
        full = 1.0 + 0.16 * np.clip(vz / r_maj, -1.0, 1.0)
        ex = (qr - r_maj) / (w_plane * full)
        ez = lz / (h_vert * full)
        k0 = np.sqrt(ex * ex + ez * ez)
        return (k0 - 1.0) * (r_min * full)

    for _ in range(44):
        if not np.any(alive):
            break
        ai = np.nonzero(alive)[0]
        ti = t[ai]
        lx = ox0[ai] + ldx * ti
        ly = oy0[ai] + ldy * ti
        lz = oz0[ai] + ldz * ti
        vz = z_start - ti
        d = eval_ellip_d(lx, ly, lz, vz)

        better = d < best_d[ai]
        if np.any(better):
            bi = ai[better]
            best_d[bi] = d[better]
            best_t[bi] = ti[better]

        hit_now = d < 0.0006
        if np.any(hit_now):
            hi = ai[hit_now]
            hit_flag[hi] = True
            alive[hi] = False
        miss = (~hit_now) & ((ti + np.maximum(d, 0.0012)) > max_t)
        if np.any(miss):
            alive[ai[miss]] = False
        cont = (~hit_now) & (~miss)
        if np.any(cont):
            t[ai[cont]] += np.maximum(d[cont] * 0.88, 0.0008)

    aa_w = px_step * 0.92
    use_flag = hit_flag | (best_d < aa_w * 1.6)
    fi = np.nonzero(use_flag)[0]
    if fi.size > 0:
        tf = np.where(hit_flag[fi], t[fi], best_t[fi])
        lx = ox0[fi] + ldx * tf
        ly = oy0[fi] + ldy * tf
        lz = oz0[fi] + ldz * tf
        vz = z_start - tf
        full = 1.0 + 0.16 * np.clip(vz / r_maj, -1.0, 1.0)
        qr = np.maximum(np.sqrt(lx * lx + ly * ly), 1e-6)
        gx = (qr - r_maj) / ((w_plane * full) ** 2)
        gz = lz / ((h_vert * full) ** 2)
        lnx = (lx / qr) * gx
        lny = (ly / qr) * gx
        lnz = gz
        llen = np.maximum(np.sqrt(lnx * lnx + lny * lny + lnz * lnz), 1e-6)
        lnx /= llen
        lny /= llen
        lnz /= llen

        vnx = rot[0, 0] * lnx + rot[0, 1] * lny + rot[0, 2] * lnz
        vny = rot[1, 0] * lnx + rot[1, 1] * lny + rot[1, 2] * lnz
        vnz = rot[2, 0] * lnx + rot[2, 1] * lny + rot[2, 2] * lnz
        c_aa = np.where(hit_flag[fi], 1.0, smoothstep(aa_w, -aa_w, best_d[fi])) * alpha_scale

        hi_y, hi_x = idx[0][fi], idx[1][fi]
        cov[hi_y, hi_x] = c_aa
        hit_z[hi_y, hi_x] = vz
        nx_o[hi_y, hi_x] = vnx
        ny_o[hi_y, hi_x] = vny
        nz_o[hi_y, hi_x] = vnz
        front_o[hi_y, hi_x] = clamp01((vz / r_maj + 1.0) * 0.5)

    return cov, hit_z, nx_o, ny_o, nz_o, front_o


def render_medallion_rgba(
    ss_size: int,
    out_size: int,
    yaw_deg: float = 0.0,
    pitch_deg: float = 0.0,
    ring_alpha: float = 1.0,
    open_h: float = 1.0,
    open_f: float = 1.0,
    open_seam: float = 1.0,
    hex_rot_rad: float = 0.0,
    f_spin_rad: float = 0.0,
    f_swirl_amp: float = 0.0,
    dither_lsb: float = 0.0,
) -> Image.Image:
    """Render straight-alpha RGBA image suitable for SDL_BLENDMODE_BLEND (zero dark fringes)."""
    HALF = 1.12
    lin = np.linspace(-HALF, HALF, ss_size, dtype=np.float32)
    px, py = np.meshgrid(lin, -lin)
    px_step = (2.0 * HALF) / ss_size
    r2 = px * px + py * py
    r_len = np.sqrt(r2)

    hit_s = r2 <= (R_SPHERE * R_SPHERE)
    z_s = np.where(hit_s, np.sqrt(np.maximum(R_SPHERE * R_SPHERE - r2, 0.0)), -9.0)
    snx = np.where(hit_s, px / R_SPHERE, 0.0)
    sny = np.where(hit_s, py / R_SPHERE, 0.0)
    snz = np.where(hit_s, z_s / R_SPHERE, 1.0)

    s_rot = rot_y(math.radians(yaw_deg)) @ rot_x(math.radians(pitch_deg))
    inv_s = s_rot.T
    lx = inv_s[0, 0] * px + inv_s[0, 1] * py + inv_s[0, 2] * z_s
    ly = inv_s[1, 0] * px + inv_s[1, 1] * py + inv_s[1, 2] * z_s
    lz = inv_s[2, 0] * px + inv_s[2, 1] * py + inv_s[2, 2] * z_s

    front_hemi = smoothstep(-0.08, 0.14, lz)
    su = np.arctan2(lx, np.maximum(np.abs(lz), 0.04)) * R_SPHERE * 0.94
    sv = np.arcsin(np.clip(ly / R_SPHERE, -0.999, 0.999)) * R_SPHERE * 0.94

    # Pure silky rounded analytical sphere shading — zero horizontal lines!
    sphere_col = eval_studio_silver(snx, sny, snz, rough=0.14, rim_contrast=1.0)

    if open_seam > 0.005:
        arc_x = np.abs(su)
        arc_curve = 0.458 + 0.20 * (sv / R_SPHERE) ** 2
        seam_dist = np.abs(arc_x - arc_curve)
        seam_span = 0.02 + 0.35 * open_seam
        seam_taper = np.power(clamp01(1.0 - np.abs(sv) / seam_span), 0.95) * front_hemi * open_seam
        groove_w = 0.006 + 0.021 * seam_taper
        core_w = 0.0018 + 0.010 * seam_taper
        seam_groove = smoothstep(groove_w, groove_w * 0.35, seam_dist) * smoothstep(0.0, 0.08, seam_taper)
        seam_core = smoothstep(core_w, core_w * 0.15, seam_dist) * smoothstep(0.0, 0.10, seam_taper)
        seam_spill = np.exp(-(seam_dist / 0.068) ** 2) * seam_taper

        sphere_col = sphere_col * (1.0 - 0.58 * seam_groove[..., None])
        sphere_col = mix(sphere_col, np.array([0.10, 0.78, 0.32], dtype=np.float32), seam_spill * 0.24)
        sphere_col = mix(sphere_col, np.array([0.12, 0.86, 0.36], dtype=np.float32), seam_groove * 0.86)
        sphere_col = mix(sphere_col, np.array([0.84, 1.0, 0.88], dtype=np.float32), seam_core * 0.94)

    if open_h > 0.005:
        r_surf = np.sqrt(su * su + sv * sv)
        open_mask = float(smoothstep(0.02, 0.18, np.float32(open_h)))
        hex_scale = 0.04 + 0.96 * open_h
        ch, sh = math.cos(hex_rot_rad), math.sin(hex_rot_rad)
        hu = (su * ch - sv * sh) / hex_scale
        hv = (su * sh + sv * ch) / hex_scale
        d_hex_out = sd_pointy_hex(hu, hv, 0.408, fillet=0.026) * hex_scale
        d_hex_in = sd_pointy_hex(hu, hv, 0.356, fillet=0.022) * hex_scale
        d_hex_trim = sd_pointy_hex(hu, hv, 0.334, fillet=0.020) * hex_scale

        hex_drop = np.exp(-((np.maximum(d_hex_out, 0.0)) / 0.024) ** 2) * (d_hex_out > 0.0) * front_hemi * open_mask
        sphere_col = sphere_col * (1.0 - 0.40 * hex_drop[..., None])

        hx_g, hy_g = smooth_normal_from_sdf(d_hex_out, px_step, slope=0.68)
        b_l_dir = clamp01((-hx_g * 0.52 + hy_g * 0.72) * 0.5 + 0.56)
        bnx = np.clip(snx * 0.46 + hx_g * 0.62, -0.96, 0.96)
        bny = np.clip(sny * 0.46 + hy_g * 0.62, -0.96, 0.96)
        bnz = np.sqrt(np.maximum(1.0 - bnx * bnx - bny * bny, 0.02))
        bevel_col = eval_studio_silver(bnx, bny, bnz, rough=0.02, rim_contrast=0.0)
        bevel_col = clamp01(bevel_col * (0.72 + 0.48 * b_l_dir[..., None]))
        bezel_aa = smoothstep(px_step * 1.15, -px_step * 1.15, d_hex_out) * smoothstep(-px_step * 1.15, px_step * 1.15, d_hex_in) * front_hemi * open_mask
        sphere_col = mix(sphere_col, bevel_col, bezel_aa)

        recess_aa = smoothstep(px_step * 1.15, -px_step * 1.15, d_hex_in) * front_hemi * open_mask
        ti_bot = np.array([0.095, 0.125, 0.160], dtype=np.float32)
        ti_top = np.array([0.245, 0.305, 0.370], dtype=np.float32)
        recess_col = mix(ti_bot, ti_top, clamp01((hv + 0.35) / 0.70))
        recess_col = recess_col * (1.0 - 0.45 * np.exp(-(d_hex_in / 0.019) ** 2)[..., None])
        trim_w = np.exp(-(d_hex_trim / 0.0055) ** 2)
        recess_col = mix(recess_col, np.array([0.76, 0.83, 0.90], dtype=np.float32), trim_w * 0.58)
        glass_arc = smoothstep(0.08, -0.02, sv * 0.85 - su * 0.42 - 0.06) * 0.09
        glass_sheen = np.exp(-((sv - 0.20 + su * 0.30) / 0.12) ** 2) * 0.11
        recess_col = clamp01(recess_col + (glass_arc + glass_sheen)[..., None])

        cut_glow = math.sin(clampf(open_h) * math.pi)
        if cut_glow > 0.01:
            rim_band = np.exp(-(d_hex_out / 0.032) ** 2) * front_hemi * cut_glow
            sphere_col = clamp01(sphere_col + rim_band[..., None] * np.array([0.16, 0.92, 0.38], dtype=np.float32) * 0.85)
            core_wash = np.exp(-(r_surf / (0.28 * hex_scale + 0.04)) ** 2) * cut_glow
            recess_col = clamp01(recess_col + core_wash[..., None] * np.array([0.16, 0.88, 0.38], dtype=np.float32) * 0.52)

        if open_f > 0.01:
            f_mask = float(smoothstep(0.04, 0.24, np.float32(open_f)))
            f_scale = 0.22 + 0.78 * ease_out_cubic(open_f)
            core_ang = f_spin_rad + f_swirl_amp * np.exp(-r_surf / 0.34)
            ca_f = np.cos(core_ang)
            sa_f = np.sin(core_ang)
            fu = (su * ca_f - sv * sa_f) / f_scale
            fv = (su * sa_f + sv * ca_f) / f_scale
            d_f = sd_faber_f(fu, fv, 0.238, fillet=0.007) * f_scale
            morph_energy = math.sin(clampf(open_f) * math.pi)

            f_spill = np.exp(-(np.maximum(d_f, 0.0) / (0.078 + 0.036 * morph_energy)) ** 2)
            recess_col = mix(recess_col, np.array([0.11, 0.84, 0.36], dtype=np.float32), clamp01(f_spill * (0.34 + 0.32 * morph_energy) * f_mask))
            f_seat = np.exp(-(np.maximum(d_f - 0.007, 0.0) / 0.012) ** 2) * (d_f > 0.0) * f_mask
            recess_col = recess_col * (1.0 - 0.62 * f_seat[..., None])

            fx_g, fy_g = smooth_normal_from_sdf(d_f, px_step, slope=0.72)
            fnx = np.clip(fx_g * 0.85 + snx * 0.25, -0.96, 0.96)
            fny = np.clip(fy_g * 0.85 + sny * 0.25, -0.96, 0.96)
            fnz = np.sqrt(np.maximum(1.0 - fnx * fnx - fny * fny, 0.03))
            f_chrome = eval_studio_silver(fnx, fny, fnz, rough=0.015, rim_contrast=0.0)
            f_outer_aa = smoothstep(0.012 + px_step, 0.012 - px_step, d_f) * f_mask
            recess_col = mix(recess_col, f_chrome, f_outer_aa)

            f_core_aa = smoothstep(-0.016 + px_step, -0.016 - px_step, d_f) * f_mask
            core_t = clamp01((-d_f - 0.018) / 0.044)
            em_deep = np.array([0.04, 0.44, 0.17], dtype=np.float32)
            em_mid = np.array([0.12, 0.83, 0.34], dtype=np.float32)
            em_bright = np.array([0.66, 1.0, 0.60], dtype=np.float32)
            em_col = mix(em_deep, em_mid, clamp01(core_t * 0.95 + (sv + 0.18) * 0.55))
            em_col = mix(em_col, em_bright, np.power(core_t, 1.55) * 0.72)
            if morph_energy > 0.01:
                em_col = clamp01(em_col + (0.34 * morph_energy) * np.array([0.64, 1.0, 0.72], dtype=np.float32))
            f_glass_hi = np.exp(-((sv - 0.15 - su * 0.12) / 0.065) ** 2) * 0.26
            f_glass_hi += np.exp(-((sv - 0.00 - su * 0.12) / 0.055) ** 2) * 0.16
            em_col = clamp01(em_col + f_glass_hi[..., None] * np.array([0.75, 1.0, 0.80], dtype=np.float32))
            recess_col = mix(recess_col, em_col, f_core_aa)

        sphere_col = mix(sphere_col, recess_col, recess_aa)

    if ring_alpha > 0.005:
        rcov, z_r, rnx, rny, rnz, front_f = trace_ring_aa(px, py, px_step, RING_ROT, alpha_scale=ring_alpha)

        inv_r = RING_ROT.T
        sh_px = px - 0.012
        sh_py = py + 0.036
        sh_z = np.sqrt(np.maximum(R_SPHERE * R_SPHERE - (sh_px * sh_px + sh_py * sh_py), 0.0))
        slx = inv_r[0, 0] * sh_px + inv_r[0, 1] * sh_py + inv_r[0, 2] * sh_z
        sly = inv_r[1, 0] * sh_px + inv_r[1, 1] * sh_py + inv_r[1, 2] * sh_z
        slz = inv_r[2, 0] * sh_px + inv_r[2, 1] * sh_py + inv_r[2, 2] * sh_z
        d_tor = np.sqrt((np.sqrt(slx * slx + sly * sly) - R_MAJ) ** 2 + slz * slz) - 0.042
        sh_front = smoothstep(-0.08, 0.25, sh_z) * smoothstep(0.08, -0.04, -sly) * ring_alpha
        sh_w = np.exp(-(np.maximum(d_tor, 0.0) / 0.095) ** 2) * sh_front * 0.24
        sphere_col = sphere_col * (1.0 - sh_w[..., None])
        em_bounce = np.exp(-(np.maximum(d_tor, 0.0) / 0.14) ** 2) * sh_front * 0.20
        sphere_col = mix(sphere_col, np.array([0.22, 0.90, 0.40], dtype=np.float32), em_bounce)

        r_em = eval_emerald_glass(rnx, rny, rnz)
        r_sil = eval_studio_silver(rnx, rny, rnz, rough=0.01, rim_contrast=0.0)
        r_col = mix(r_em, r_sil, np.power(clamp01(1.0 - np.abs(rnz)), 3.2) * 0.36)
        fil = np.power(clamp01(rnz), 5.5) * (0.35 + 0.65 * front_f)
        r_col = mix(r_col, np.array([0.88, 1.0, 0.90], dtype=np.float32), fil * 0.56)
        r_col = clamp01(r_col * (0.85 + 0.15 * front_f)[..., None])
    else:
        rcov = np.zeros_like(px)
        z_r = np.full_like(px, -9.0)
        r_col = np.zeros((*px.shape, 3), dtype=np.float32)

    s_aa = smoothstep(px_step * 0.92, -px_step * 0.92, r_len - R_SPHERE)
    front_ring_a = np.where(z_r > z_s, rcov, 0.0)
    back_ring_a = np.where((z_r <= z_s) | (s_aa <= 0.001), rcov, 0.0)

    rgb = r_col * back_ring_a[..., None]
    alpha = back_ring_a.copy()

    out_a = s_aa + alpha * (1.0 - s_aa)
    rgb = np.where(
        out_a[..., None] > 1e-5,
        (sphere_col * s_aa[..., None] + rgb * (1.0 - s_aa[..., None])) / np.maximum(out_a[..., None], 1e-5),
        0.0,
    )
    alpha = out_a

    out_a2 = front_ring_a + alpha * (1.0 - front_ring_a)
    rgb = np.where(
        out_a2[..., None] > 1e-5,
        (r_col * front_ring_a[..., None] + rgb * (1.0 - front_ring_a[..., None])) / np.maximum(out_a2[..., None], 1e-5),
        0.0,
    )
    alpha = out_a2

    # Premultiplied Lanczos downsample -> cleanly un-premultiply for SDL_BLENDMODE_BLEND
    pm = np.concatenate([rgb * alpha[..., None], alpha[..., None]], axis=-1)
    if ss_size != out_size:
        pil_pm = Image.fromarray(np.clip(np.round(pm * 255.0), 0, 255).astype(np.uint8), mode="RGBA").resize(
            (out_size, out_size), Image.Resampling.LANCZOS
        )
        pm_out = np.asarray(pil_pm, dtype=np.float32) / 255.0
    else:
        pm_out = pm

    a_s = pm_out[..., 3:4]
    rgb_s = np.where(a_s > 1e-4, pm_out[..., :3] / np.maximum(a_s, 1e-4), 0.0)
    if dither_lsb > 0.0:
        rng = np.random.default_rng(2005360)
        dither = (rng.random((out_size, out_size, 1), dtype=np.float32) - rng.random((out_size, out_size, 1), dtype=np.float32)) * (dither_lsb / 255.0)
        rgb_s = np.where(a_s > 0.02, np.clip(rgb_s + dither, 0.0, 1.0), rgb_s)
    final_u8 = np.clip(np.round(np.concatenate([np.clip(rgb_s, 0.0, 1.0), a_s], axis=-1) * 255.0), 0, 255).astype(np.uint8)
    return Image.fromarray(final_u8, mode="RGBA")


def build_studio_bg(out_path: Path) -> None:
    """Render 1920x1080 bright pearl-white & cool brushed-silver cyclorama studio."""
    W, H = 1920, 1080
    floor_v = 0.675

    u = np.linspace(0.0, 1.0, W, dtype=np.float32)[None, :]
    v = np.linspace(0.0, 1.0, H, dtype=np.float32)[:, None]
    dx = (u - 0.5) * (W / H)
    r_sky = np.sqrt(dx * dx * 0.72 + ((v - 0.24) * 1.15) ** 2)

    dome = mix([0.985, 0.992, 0.998], [0.905, 0.928, 0.950], smoothstep(0.05, 0.62, r_sky))
    dome = mix(dome, [0.755, 0.795, 0.838], smoothstep(0.50, 1.32, r_sky))
    cove = np.exp(-((v - (floor_v - 0.020)) / 0.055) ** 2) * np.exp(-(dx * 0.85) ** 2)
    dome = mix(dome, [0.975, 0.988, 0.996], cove * 0.65)

    vf = np.clip((v - floor_v) / (1.0 - floor_v), 0.0, 1.0)
    r_fl = np.sqrt(dx * dx * 0.65 + (vf * 0.95) ** 2)
    floor = mix([0.935, 0.952, 0.968], [0.855, 0.885, 0.914], smoothstep(0.06, 0.56, r_fl))
    floor = mix(floor, [0.778, 0.816, 0.856], smoothstep(0.45, 1.25, r_fl))

    seam = np.exp(-((v - floor_v) / 0.008) ** 2) * np.exp(-(dx * 0.72) ** 2)
    img = mix(dome, floor, smoothstep(floor_v - 0.012, floor_v + 0.012, v))
    img = mix(img, [0.99, 0.995, 1.0], seam * 0.40)

    vig = smoothstep(0.68, 1.38, np.sqrt(dx * dx * 0.68 + (v - 0.48) ** 2))
    img = clamp01(img * (1.0 - 0.095 * vig[..., None]))

    rng = np.random.default_rng(3602005)
    dither = (rng.random((H, W, 1), dtype=np.float32) - rng.random((H, W, 1), dtype=np.float32)) * (1.0 / 255.0)
    out_u8 = np.clip(np.round((img + dither) * 255.0), 0, 255).astype(np.uint8)
    Image.fromarray(out_u8, mode="RGB").save(out_path, format="JPEG", quality=95, subsampling=0, optimize=True)


def build_morph_atlas(out_path: Path) -> None:
    """Render 5x5 grid (25 frames x 400x400, 2x-SSAA) of the twisting emerald carve morph."""
    atlas_w = MORPH_COLS * MORPH_CELL
    atlas_h = MORPH_ROWS * MORPH_CELL
    atlas = Image.new("RGBA", (atlas_w, atlas_h), (0, 0, 0, 0))
    total = MORPH_COLS * MORPH_ROWS

    for idx in range(total):
        t_k = MORPH_T0 + (idx / float(total - 1)) * (MORPH_T1 - MORPH_T0)
        turn_u = ease_out_back(inv_lerp(0.06, 2.26, t_k)) if t_k < 2.26 else 1.0
        yaw_deg = -96.0 * (1.0 - turn_u)
        pitch_deg = 14.0 * (1.0 - ease_out_cubic(inv_lerp(0.06, 2.22, t_k)))
        open_h = ease_out_cubic(inv_lerp(0.65, 2.02, t_k))
        open_f = ease_in_out_cubic(inv_lerp(0.84, 2.22, t_k))
        open_seam = ease_out_cubic(inv_lerp(0.75, 2.10, t_k))
        hex_rot_rad = math.radians(-135.0) * math.pow(1.0 - open_h, 1.35)
        f_spin_rad = math.radians(-165.0) * math.pow(1.0 - open_f, 1.40)
        f_swirl_amp = -1.15 * math.sin(clampf(open_f) * math.pi)
        ring_lock = ease_in_out_cubic(inv_lerp(1.88, 2.26, t_k))

        cell_img = render_medallion_rgba(
            MORPH_CELL * 2, MORPH_CELL,
            yaw_deg=yaw_deg, pitch_deg=pitch_deg,
            ring_alpha=ring_lock,
            open_h=open_h, open_f=open_f, open_seam=open_seam,
            hex_rot_rad=hex_rot_rad, f_spin_rad=f_spin_rad, f_swirl_amp=f_swirl_amp,
        )
        col = idx % MORPH_COLS
        row = idx // MORPH_COLS
        atlas.paste(cell_img, (col * MORPH_CELL, row * MORPH_CELL))

    atlas.save(out_path, format="PNG", optimize=True)


def build_wordmark_png(out_path: Path) -> tuple[float, float, float, float]:
    """Render 3200x640 -> 1600x320 clean modern architectural FABERONLINE lockup."""
    SW, SH = 3200, 640
    canvas = Image.new("RGBA", (SW, SH), (0, 0, 0, 0))
    tmp = ImageDraw.Draw(Image.new("L", (16, 16), 0))

    px_sz = int(round(SH * 0.372))
    f_fab = ImageFont.truetype(str(FONT_BOLD), px_sz)
    f_onl = ImageFont.truetype(str(FONT_MED), px_sz)
    tr_fab = px_sz * 0.105
    tr_onl = px_sz * 0.125
    gap = px_sz * 0.21

    def meas(txt: str, fnt: ImageFont.FreeTypeFont, tr: float) -> float:
        tot = 0.0
        for i, ch in enumerate(txt):
            bb = tmp.textbbox((0, 0), ch, font=fnt)
            tot += (bb[2] - bb[0]) + (tr if i < len(txt) - 1 else 0.0)
        return tot

    wf = meas("FABER", f_fab, tr_fab)
    wo = meas("ONLINE", f_onl, tr_onl)
    total_w = wf + gap + wo
    sx = (SW - total_w) * 0.5
    base_y = SH * 0.565

    def draw_m(txt: str, fnt: ImageFont.FreeTypeFont, tr: float, x0: float) -> Image.Image:
        m = Image.new("L", (SW, SH), 0)
        dm = ImageDraw.Draw(m)
        x = x0
        for ch in txt:
            bb = dm.textbbox((0, 0), ch, font=fnt)
            dm.text((x - bb[0], base_y), ch, font=fnt, fill=255, anchor="ls")
            x += (bb[2] - bb[0]) + tr
        return m

    mf = draw_m("FABER", f_fab, tr_fab, sx)
    mo = draw_m("ONLINE", f_onl, tr_onl, sx + wf + gap)
    ma = Image.fromarray(np.maximum(np.asarray(mf), np.asarray(mo)), mode="L")
    sh = Image.new("RGBA", (SW, SH), (15, 23, 42, 0))
    sh.putalpha(ma.filter(ImageFilter.GaussianBlur(radius=6.0)).point(lambda a: int(a * 0.11)))
    canvas.alpha_composite(sh, dest=(0, 4))

    def vgrad(stops: list[tuple[float, tuple[int, int, int]]]) -> Image.Image:
        col = Image.new("RGBA", (1, SH), (0, 0, 0, 0))
        y0, y1 = int(base_y - px_sz * 0.8), int(base_y + px_sz * 0.05)
        span = max(1, y1 - y0)
        for y in range(SH):
            u = clampf((y - y0) / span)
            rgb = stops[-1][1]
            for i in range(len(stops) - 1):
                t0, c0 = stops[i]
                t1, c1 = stops[i + 1]
                if u <= t1:
                    f = 0.0 if t1 <= t0 else (u - t0) / (t1 - t0)
                    rgb = tuple(int(c0[k] + (c1[k] - c0[k]) * f) for k in range(3))
                    break
            col.putpixel((0, y), (*rgb, 255))
        return col.resize((SW, SH), Image.Resampling.NEAREST)

    lf = Image.new("RGBA", (SW, SH), (0, 0, 0, 0))
    lf.paste(vgrad([(0.0, (28, 38, 48)), (0.34, (60, 74, 88)), (0.52, (24, 33, 42)), (1.0, (70, 86, 102))]), (0, 0), mf)
    canvas = Image.alpha_composite(canvas, lf)

    lo = Image.new("RGBA", (SW, SH), (0, 0, 0, 0))
    lo.paste(vgrad([(0.0, (34, 200, 86)), (0.40, (20, 162, 66)), (0.55, (14, 134, 54)), (1.0, (70, 224, 92))]), (0, 0), mo)
    canvas = Image.alpha_composite(canvas, lo)

    ly0 = int(round(base_y + px_sz * 0.165))
    lh = max(3, int(round(SH * 0.0095)))
    lx0, lx1 = int(sx - 24), int(sx + total_w + 24)
    lw = max(1, lx1 - lx0)
    ul = np.linspace(0.0, 1.0, lw, dtype=np.float32)
    fade = smoothstep(0.0, 0.14, ul) * smoothstep(1.0, 0.86, ul)
    em_m = smoothstep(0.18, 0.44, ul) * smoothstep(0.95, 0.66, ul)
    lrgb = np.array([128, 146, 166], dtype=np.float32)[None, :] + np.array([-106, 32, -94], dtype=np.float32)[None, :] * em_m[:, None]
    la = np.zeros((lh, lw, 4), dtype=np.uint8)
    la[..., :3] = np.clip(np.round(lrgb), 0, 255).astype(np.uint8)[None, :, :]
    la[..., 3] = np.clip(np.round(fade * 225.0), 0, 255).astype(np.uint8)[None, :]
    canvas.alpha_composite(Image.fromarray(la, mode="RGBA"), dest=(lx0, ly0))

    arr = np.asarray(canvas, dtype=np.float32) / 255.0
    pm = np.concatenate([arr[..., :3] * arr[..., 3:4], arr[..., 3:4]], axis=-1)
    pm_sm = np.asarray(
        Image.fromarray(np.clip(np.round(pm * 255.0), 0, 255).astype(np.uint8), mode="RGBA").resize(
            (1600, 320), Image.Resampling.LANCZOS
        ),
        dtype=np.float32,
    ) / 255.0
    a_sm = pm_sm[..., 3:4]
    rgb_sm = np.where(a_sm > 1e-4, pm_sm[..., :3] / np.maximum(a_sm, 1e-4), 0.0)
    final_u8 = np.clip(np.round(np.concatenate([np.clip(rgb_sm, 0.0, 1.0), a_sm], axis=-1) * 255.0), 0, 255).astype(np.uint8)
    Image.fromarray(final_u8, mode="RGBA").save(out_path, format="PNG", optimize=True)

    ys, xs = np.nonzero(a_sm[..., 0] > 0.03)
    return float(xs.min()) / 1600.0, float(xs.max() + 1) / 1600.0, float(ys.min()) / 320.0, float(ys.max() + 1) / 320.0


def main() -> int:
    t0 = time.time()
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for font_path in (FONT_BOLD, FONT_MED):
        if not font_path.is_file():
            raise SystemExit(f"Missing required font: {font_path}")

    for old in OBSOLETE_FILES:
        p = OUT_DIR / old
        if p.is_file():
            p.unlink()
            print(f"Removed obsolete asset: {old}")

    print("1/5: intro_studio_bg.jpg (1920x1080)...")
    build_studio_bg(OUT_DIR / "intro_studio_bg.jpg")

    print("2/5: intro_sphere_pure.png (1280->640 SSAA)...")
    render_medallion_rgba(
        1280, 640, yaw_deg=0.0, pitch_deg=0.0, ring_alpha=0.0,
        open_h=0.0, open_f=0.0, open_seam=0.0, dither_lsb=0.5,
    ).save(OUT_DIR / "intro_sphere_pure.png", format="PNG", optimize=True)

    print("3/5: intro_morph_atlas.png (5x5 x 400x400, 2x-SSAA)...")
    build_morph_atlas(OUT_DIR / "intro_morph_atlas.png")

    print("4/5: intro_emblem.png (2048->1024 SSAA)...")
    render_medallion_rgba(
        2048, 1024, yaw_deg=0.0, pitch_deg=0.0, ring_alpha=1.0,
        open_h=1.0, open_f=1.0, open_seam=1.0, dither_lsb=0.5,
    ).save(OUT_DIR / "intro_emblem.png", format="PNG", optimize=True)

    print("5/5: intro_wordmark.png (3200->1600 SSAA)...")
    u0, u1, v0, v1 = build_wordmark_png(OUT_DIR / "intro_wordmark.png")
    vc = (v0 + v1) * 0.5

    for name in (
        "intro_studio_bg.jpg",
        "intro_sphere_pure.png",
        "intro_morph_atlas.png",
        "intro_emblem.png",
        "intro_wordmark.png",
    ):
        p = OUT_DIR / name
        print(f"  {name}: {p.stat().st_size:,} bytes")
    print(f"WORDMARK_BBOX u0={u0:.6f} u1={u1:.6f} v0={v0:.6f} v1={v1:.6f} vc={vc:.6f}")
    print(f"DONE in {time.time() - t0:.1f}s")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
