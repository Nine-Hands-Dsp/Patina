#!/usr/bin/env python3
"""Rendu procédural des potards de Patina (lumière en haut à gauche à 45°).
Famille « broadcast » : jupe en bakélite noire brillante + insert en aluminium tourné (spun),
index gravé sur l'alu et trait crème sur la jupe. Ombre portée et occlusion séparées."""
import numpy as np
from PIL import Image, ImageFilter

L = np.array([-1.0, -1.0, 1.25]); L /= np.linalg.norm(L)       # 45° haut-gauche
PHI_L = np.arctan2(-1.0, -1.0)                                   # direction écran de la lumière
H = (L + np.array([0, 0, 1.0])); H /= np.linalg.norm(H)


def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def knob_layers(px, angle_deg=0.0, variant="big", ss=3):
    """Retourne dict de calques RGBA (taille px) : shadow, body(rotatif), highlight(fixe)."""
    N = px * ss
    y, x = np.mgrid[0:N, 0:N].astype(np.float64)
    c = (N - 1) / 2
    u, v = (x - c) / (N / 2), (y - c) / (N / 2)        # -1..1
    r = np.hypot(u, v)
    th = np.arctan2(v, u)
    R = 0.94                                          # rayon de la jupe dans le cadre
    rn = r / R
    insert = 0.60 if variant == "big" else (0.0 if variant == "plain" else 0.50)
    # ---- profil de hauteur ----
    z = np.zeros_like(r)
    side = (rn > 0.80) & (rn <= 1.0)
    z = np.where(rn <= 0.80, 0.30 + 0.04 * (1 - (rn / 0.80) ** 2), z)
    z = np.where(side, 0.30 * (0.5 + 0.5 * np.cos(np.pi * (rn - 0.80) / 0.20)), z)
    bev = (rn > insert - 0.04) & (rn <= insert)
    z = np.where(bev, 0.31 - 0.07 * smooth(insert - 0.04, insert, rn) * 0 - 0.06 * (1 - smooth(insert - 0.04, insert, rn)), z)
    z = np.where(rn <= insert - 0.04, 0.25, z)
    zz = z * N * 0.30
    gy, gx = np.gradient(zz)
    n = np.dstack([-gx, -gy, np.ones_like(zz)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    ndl = np.clip(n @ L, 0, 1)
    ndh = np.clip(n @ H, 0, 1)
    alpha = smooth(1.0, 0.985, rn)                     # anti-crénelage du bord
    # ---- bakélite ----
    base = np.array([0.045, 0.042, 0.040])
    bak = base * (0.35 + 0.9 * ndl)[..., None] + (0.50 * ndh ** 40 + 0.16 * ndh ** 7)[..., None]
    rim = np.exp(-((rn - 0.84) / 0.06) ** 2) * np.clip(np.cos(th - PHI_L), 0, 1) ** 2
    rimd = np.exp(-((rn - 0.84) / 0.06) ** 2) * np.clip(-np.cos(th - PHI_L), 0, 1) ** 2
    bak = bak + (0.20 * rim)[..., None] - (0.02 * rimd)[..., None]
    # léger voile de dégradé (lumière d'ambiance plus forte en haut à gauche)
    amb = 0.04 * np.clip(-(u + v) / 2.0, -1, 1)
    bak = bak + amb[..., None]
    # ---- aluminium tourné (insert) ----
    rng = np.random.default_rng(5)
    rings = rng.normal(0, 1, 4096)
    ridx = np.clip((rn / max(insert, 0.5) * 4095).astype(int), 0, 4095)
    ringtex = np.convolve(rings, np.ones(3) / 3, "same")[ridx]
    aniso = np.abs(np.cos(th - PHI_L)) ** 18 + 0.55 * np.abs(np.cos(th - PHI_L)) ** 3     # « nœud papillon »
    alu = 0.50 + 0.10 * ndl + 0.36 * aniso + 0.025 * ringtex
    alu = alu + 0.06 * np.clip(-(u + v), -1, 1)
    alu = np.clip(alu, 0, 0.93)
    alu_rgb = np.dstack([alu * 1.0, alu * 0.985, alu * 0.96])
    # bevel de l'insert : arête claire en haut à gauche, sombre en bas à droite
    m_ins = smooth(insert - 0.035, insert - 0.05, rn) if insert > 0 else np.zeros_like(rn)
    body = bak * (1 - m_ins[..., None]) + alu_rgb * m_ins[..., None]
    edge = np.exp(-((rn - (insert - 0.042)) / 0.010) ** 2)
    if insert > 0:
        body += (0.22 * np.cos(th - PHI_L) * edge)[..., None]
    # ---- index ----
    a = np.radians(angle_deg)
    dirx, diry = np.sin(a), -np.cos(a)
    along = u * dirx + v * diry
    perp = np.abs(u * diry - v * dirx)
    groove = (along > 0.06) & (along < (insert - 0.08) * R) if insert > 0 else np.zeros_like(rn, bool)
    gw = 0.020 if variant == "big" else 0.032
    gm = smooth(gw, gw * 0.5, perp) * groove
    # gravure : fond sombre + liseré clair côté bas-droit (lumière haut-gauche)
    body = body * (1 - 0.82 * gm[..., None])
    lip = smooth(gw * 1.6, gw * 1.05, perp) * (1 - smooth(gw, gw * 0.7, perp)) * groove
    side_sign = np.sign((u * diry - v * dirx) * -1 * (dirx + diry + 1e-6))
    body += (0.10 * lip)[..., None]
    # trait crème sur la jupe
    sk = (along > (insert + 0.03) * R) & (along < 0.77 * R) if insert > 0 else (along > 0.42 * R) & (along < 0.74 * R)
    sw = 0.026 if variant == "big" else 0.040
    sm = smooth(sw, sw * 0.6, perp) * sk
    cream = np.array([0.93, 0.88, 0.76]) * (0.75 + 0.35 * ndl)[..., None]
    body = body * (1 - sm[..., None]) + cream * sm[..., None]
    body = np.clip(body, 0, 1)
    rgba = np.dstack([body, alpha])
    img = Image.fromarray((rgba * 255).astype(np.uint8), "RGBA").resize((px, px), Image.LANCZOS)
    return img


def shadow_layer(px, pad, strength=0.75, offset=0.075, blur=0.07, ao=0.5):
    """Ombre portée à 45° vers le bas à droite + occlusion de contact, sur un cadre px+2pad."""
    S = px + 2 * pad
    sh = Image.new("L", (S, S), 0)
    from PIL import ImageDraw
    d = ImageDraw.Draw(sh)
    o = offset * px
    rr = 0.94 * px / 2
    cx = S / 2
    d.ellipse([cx - rr + o, cx - rr + o, cx + rr + o, cx + rr + o], fill=int(255 * strength))
    sh = sh.filter(ImageFilter.GaussianBlur(blur * px))
    a2 = Image.new("L", (S, S), 0)
    d2 = ImageDraw.Draw(a2)
    rr2 = rr * 1.02
    d2.ellipse([cx - rr2 + o * 0.25, cx - rr2 + o * 0.25, cx + rr2 + o * 0.25, cx + rr2 + o * 0.25], fill=int(255 * ao))
    a2 = a2.filter(ImageFilter.GaussianBlur(0.025 * px))
    m = np.maximum(np.asarray(sh, np.float32), np.asarray(a2, np.float32))
    out = np.zeros((S, S, 4), np.uint8)
    out[..., 0:3] = (8, 6, 4)
    out[..., 3] = m.astype(np.uint8)
    return Image.fromarray(out, "RGBA")


def knob_sprite(px, angle, variant="big", pad=None, part="all", **shkw):
    pad = pad if pad is not None else int(px * 0.22)
    sh = shadow_layer(px, pad, **shkw)
    k = knob_layers(px, angle, variant)
    if part == "shadow":
        return sh, pad
    if part == "body":
        out = Image.new("RGBA", sh.size, (0, 0, 0, 0)); out.alpha_composite(k, (pad, pad)); return out, pad
    sh.alpha_composite(k, (pad, pad))
    return sh, pad


if __name__ == "__main__":
    s, p = knob_sprite(400, 30, "big")
    bg = Image.new("RGBA", s.size, (232, 221, 193, 255)); bg.alpha_composite(s); bg.save("knob_test_big.png")
    s, p = knob_sprite(160, -60, "small")
    bg = Image.new("RGBA", s.size, (90, 40, 25, 255)); bg.alpha_composite(s); bg.resize((s.size[0]*2, s.size[1]*2)).save("knob_test_small.png")


def bar_knob(px, angle_deg=0.0, ss=3):
    """Potard crème à barre en relief (façon RC-20 v1), lumière haut-gauche 45°."""
    N = px * ss
    y, x = np.mgrid[0:N, 0:N].astype(np.float64)
    c = (N - 1) / 2
    u, v = (x - c) / (N / 2), (y - c) / (N / 2)
    R = 0.94
    rn = np.hypot(u, v) / R
    th = np.arctan2(v, u)
    a = np.radians(angle_deg)
    dx, dy = np.sin(a), -np.cos(a)
    along = (u * dx + v * dy) / R
    perp = np.abs(u * dy - v * dx) / R
    dome = 0.10 * np.clip(1 - rn ** 2, 0, 1) + 0.18 * smooth(1.0, 0.90, rn)
    bar = 0.075 * smooth(0.36, 0.28, perp) * smooth(0.97, 0.86, rn)
    z = dome + bar
    zz = z * N * 0.55
    gy, gx = np.gradient(zz)
    n = np.dstack([-gx, -gy, np.ones_like(zz)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
    ndl = np.clip(n @ L, 0, 1); ndh = np.clip(n @ H, 0, 1)
    base = np.array([0.86, 0.82, 0.75])
    col = base * (0.42 + 0.62 * ndl)[..., None] + (0.18 * ndh ** 18 + 0.06 * ndh ** 4)[..., None]
    col += (0.05 * np.clip(-(u + v), -1, 1))[..., None]
    # léger grain satiné
    rng = np.random.default_rng(3)
    col += (rng.normal(0, 0.012, rn.shape))[..., None]
    # index noir à l'extrémité de la barre
    pm = smooth(0.062, 0.042, perp) * smooth(0.36, 0.40, along) * smooth(0.80, 0.76, along)
    col = col * (1 - 0.9 * pm[..., None]) + np.array([0.08, 0.075, 0.07]) * 0.9 * pm[..., None]
    alpha = smooth(1.0, 0.985, rn)
    rgba = np.dstack([np.clip(col, 0, 1), alpha])
    return Image.fromarray((rgba * 255).astype(np.uint8), "RGBA").resize((px, px), Image.LANCZOS)


def bar_sprite(px, angle, pad=None, part="all", **shkw):
    pad = pad if pad is not None else int(px * 0.22)
    sh = shadow_layer(px, pad, **shkw)
    if part == "shadow":
        return sh, pad
    k = bar_knob(px, angle)
    out = Image.new("RGBA", sh.size, (0, 0, 0, 0)) if part == "body" else sh
    out.alpha_composite(k, (pad, pad))
    return out, pad


# ---------------------------------------------------------------- calques pour nh::Knob
# cap : matiere eclairee de face (symetrique, peut tourner) ; highlight : ce que la lumiere a 45 deg ajoute
# ou retire (fixe) ; marker : index seul ; shadow : ombre portee centree (decalage ajoute par le code).
def _overlay(A, C, alpha):
    """Calque blanc / noir qui transforme A en C par simple melange (A, C en niveaux de gris 0..1)."""
    up = C >= A
    a_w = np.where(up, (C - A) / np.maximum(1e-4, 1 - A), 0)
    a_b = np.where(~up, (A - C) / np.maximum(1e-4, A), 0)
    rgb = np.where(up[..., None], 1.0, 0.0) * np.ones(A.shape + (3,))
    al = np.clip(np.where(up, a_w, a_b), 0, 1) * alpha
    return np.dstack([rgb, al])


def _lum(rgb):
    return rgb[..., 0] * 0.299 + rgb[..., 1] * 0.587 + rgb[..., 2] * 0.114


def _img(rgba, px):
    return Image.fromarray((np.clip(rgba, 0, 1) * 255).astype(np.uint8), "RGBA").resize((px, px), Image.LANCZOS)


def _render(N, kind, light, with_bar=True, with_marker=False, angle=0.0, spec=True):
    """Rendu RGBA (N x N) d'un potard ; light = vecteur de lumiere."""
    Lv = np.array(light, float); Lv /= np.linalg.norm(Lv)
    Hv = Lv + np.array([0, 0, 1.0]); Hv /= np.linalg.norm(Hv)
    y, x = np.mgrid[0:N, 0:N].astype(np.float64)
    c = (N - 1) / 2
    u, v = (x - c) / (N / 2), (y - c) / (N / 2)
    R = 0.94
    rn = np.hypot(u, v) / R
    a = np.radians(angle); dx, dy = np.sin(a), -np.cos(a)
    along = (u * dx + v * dy) / R; perp = np.abs(u * dy - v * dx) / R
    if kind == "bar":
        z = 0.10 * np.clip(1 - rn ** 2, 0, 1) + 0.18 * smooth(1.0, 0.90, rn)
        if with_bar:
            z = z + 0.045 * smooth(0.37, 0.27, perp) * smooth(0.97, 0.86, rn)
        zz = z * N * 0.55
        base = np.array([0.90, 0.86, 0.78]); kd, ks1, ks2, amb = 0.62, 0.18, 0.06, 0.42
    else:
        z = np.where(rn <= 0.80, 0.30 + 0.04 * (1 - (rn / 0.80) ** 2), 0.30 * (0.5 + 0.5 * np.cos(np.pi * (np.clip(rn, 0.8, 1) - 0.80) / 0.20)))
        zz = z * N * 0.30
        base = np.array([0.045, 0.042, 0.040]); kd, ks1, ks2, amb = 0.9, 0.50, 0.16, 0.35
    gy, gx = np.gradient(zz)
    n = np.dstack([-gx, -gy, np.ones_like(zz)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
    ndl = np.clip(n @ Lv, 0, 1); ndh = np.clip(n @ Hv, 0, 1)
    col = base * (amb + kd * ndl)[..., None]
    if spec:
        col = col + (ks1 * ndh ** (18 if kind == "bar" else 40) + ks2 * ndh ** (4 if kind == "bar" else 7))[..., None]
    if kind != "bar" and spec:
        th = np.arctan2(v, u); phl = np.arctan2(Lv[1], Lv[0]) if abs(Lv[0]) + abs(Lv[1]) > 1e-6 else None
        if phl is not None:
            rim = np.exp(-((rn - 0.84) / 0.06) ** 2) * np.clip(np.cos(th - phl), 0, 1) ** 2
            col = col + (0.20 * rim)[..., None]
    if with_marker:
        if kind == "bar":
            pm = smooth(0.062, 0.042, perp) * smooth(0.36, 0.40, along) * smooth(0.80, 0.76, along)
            col = col * (1 - 0.9 * pm[..., None]) + np.array([0.08, 0.075, 0.07]) * 0.9 * pm[..., None]
        else:
            pm = smooth(0.040, 0.026, perp) * smooth(0.42, 0.46, along) * smooth(0.74, 0.70, along)
            col = col * (1 - pm[..., None]) + np.array([0.93, 0.88, 0.76]) * pm[..., None]
    alpha = smooth(1.0, 0.985, rn)
    return np.dstack([np.clip(col, 0, 1), alpha]), alpha


def knob_layer_set(kind, px, pad_frac=0.22, ss=3):
    """Calques (shadow, cap, marker, highlight) sur un cadre px x px, potard de diametre px / (1 + 2 pad_frac)."""
    kpx = int(round(px / (1 + 2 * pad_frac)))
    pad = (px - kpx) // 2
    N = kpx * ss
    top = [0.0, 0.0, 1.0]
    lit = [-1.0, -1.0, 1.25]
    capA, al = _render(N, kind, top, with_bar=True, spec=False)
    domeTop, _ = _render(N, kind, top, with_bar=False, spec=False)
    domeLit, _ = _render(N, kind, lit, with_bar=False)
    hi = _overlay(_lum(domeTop[..., :3]), _lum(domeLit[..., :3]), al)
    # index seul : difference entre le rendu avec et sans index (meme lumiere de face)
    withM, _ = _render(N, kind, top, with_bar=True, with_marker=True, spec=False)
    diff = np.abs(withM[..., :3] - capA[..., :3]).max(axis=2)
    mk = np.dstack([withM[..., :3], np.clip(diff * 6, 0, 1) * al])
    def frame(rgba):
        out = Image.new("RGBA", (px, px), (0, 0, 0, 0)); out.alpha_composite(_img(rgba, kpx), (pad, pad)); return out
    shadow = shadow_layer(kpx, pad, strength=0.85, offset=0.0, blur=0.085, ao=0.0)
    shadow = shadow.resize((px, px), Image.LANCZOS) if shadow.size[0] != px else shadow
    return {"shadow": shadow, "cap": frame(capA), "marker": frame(mk), "highlight": frame(hi)}, kpx, pad
