#!/usr/bin/env python3
"""Patina — maquette v3 : modules au design RC-20 v1 (cartes, sélecteurs encastrés, anneaux),
rendu réaliste (lumière 45° haut-gauche, ombres, occlusion, grain). Repère 960 x 600, rendu 2x."""
import math, re, sys, pathlib, base64, io, random
import numpy as np
from PIL import Image, ImageFilter
from playwright.sync_api import sync_playwright
from knobs import knob_sprite, bar_sprite

NAME = "PATINA"
STATIC = "--static" in sys.argv          # fond seul (sans potards, curseurs, textes variables, afficheurs)
OUT = "background_full.png" if not STATIC else "background.png"
RENDER_SC = 3 if STATIC else 2
LAY = {}   # reperes ecrits dans Layout.h
HERE = pathlib.Path(__file__).parent
logo = (HERE.parent / "assets/NineHandsLogoBlack.svg").read_text()
logo_inner = re.sub(r"^<svg[^>]*>|</svg>\s*$", "", logo.strip())
W, H = 960, 650
SC = 3 if '--static' in sys.argv else 2

def b64(img):
    bio = io.BytesIO(); img.save(bio, "PNG"); return "data:image/png;base64," + base64.b64encode(bio.getvalue()).decode()

_cache = {}
def knob_img(cx, cy, d, v, variant, part="all", **kw):
    if STATIC: return ""
    ang = -135 + 270 * v
    key = (round(d, 2), round(ang, 1), variant, part, tuple(sorted(kw.items())))
    if key not in _cache:
        _cache[key] = knob_sprite(int(round(d * SC)), ang, variant, part=part, **kw)
    spr, pad = _cache[key]
    S = spr.size[0] / SC
    return f'<image href="{b64(spr)}" x="{cx - S/2:.2f}" y="{cy - S/2:.2f}" width="{S:.2f}" height="{S:.2f}"/>'

def bar_img(cx, cy, d, v, part="all", **kw):
    if STATIC: return ""
    ang = -135 + 270 * v
    key = ("bar", round(d, 2), round(ang, 1), part, tuple(sorted(kw.items())))
    if key not in _cache:
        _cache[key] = bar_sprite(int(round(d * SC)), ang, part=part, **kw)
    spr, pad = _cache[key]
    S = spr.size[0] / SC
    return f'<image href="{b64(spr)}" x="{cx - S/2:.2f}" y="{cy - S/2:.2f}" width="{S:.2f}" height="{S:.2f}"/>'

def P(cx, cy, r, a):
    t = math.radians(a); return cx + r * math.sin(t), cy - r * math.cos(t)

def arc(cx, cy, r, a0, a1):
    x0, y0 = P(cx, cy, r, a0); x1, y1 = P(cx, cy, r, a1)
    return f"M{x0:.2f},{y0:.2f} A{r},{r} 0 {1 if (a1 - a0) > 180 else 0} 1 {x1:.2f},{y1:.2f}"

# ---------------------------------------------------------------- palette (relevée sur la v1)
MODS = [  # nom, accent, haut de carte, bas de carte, label du gros potard
    ("NOISE",    "#f8502a", "#6a2e30", "#351318"),
    ("WOBBLE",   "#feb124", "#5d4630", "#2f1f19"),
    ("DISTORT",  "#f6f794", "#504f44", "#1e1a1c"),
    ("DIGITAL",  "#f4f3d6", "#48474c", "#1e1e26"),
    ("SPACE",    "#a4ebd3", "#37494f", "#151b25"),
    ("MAGNETIC", "#dde7fb", "#444657", "#1f2130"),
]
M = 6; GAP = 7.2; CW = (W - 2 * M - 5 * GAP) / 6
YD0, YD1 = 50, 124
Y0, CH = 128, 280                       # cartes
YS0, YS1 = Y0 + CH + 6, Y0 + CH + 6 + 150   # bandeau crème
YM0 = YS1                              # master

# ---------------------------------------------------------------- éléments
def label(cx, y, txt, col, size=10.5, anchor="middle", op=1):
    return f'<text x="{cx}" y="{y}" class="L" fill="{col}" font-size="{size}" text-anchor="{anchor}" opacity="{op}">{txt}</text>'

def socket(cx, cy, r=24, tab=True):
    """Logement encastré (ombre intérieure en haut à gauche, arête éclairée en bas à droite)."""
    s = [f'<circle cx="{cx}" cy="{cy}" r="{r+1.2}" fill="none" stroke="#fff" stroke-opacity=".10" stroke-width="1.4" transform="translate(.8,.8)"/>',
         f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="#141113" fill-opacity=".92"/>',
         f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="url(#wellshade)"/>']
    if tab:
        s.append(f'<rect x="{cx-6}" y="{cy+r-5}" width="12" height="8" rx="2" fill="#141113" fill-opacity=".92"/>')
    return "".join(s)

def ring_knob(cx, cy, v, acc, lab, r=24, pid=None):
    a = -135 + 270 * v
    rr = r - 7
    kk = dict(strength=0.9, offset=0.1, blur=0.09, ao=0.65)
    LAY.setdefault("knobs", []).append(dict(id=pid, x=cx, y=cy, r=rr, acc=acc, kind="ring"))
    if STATIC:
        return "".join([socket(cx, cy, r), f'<path d="{arc(cx,cy,rr,-135,135)}" stroke="#2b2628" stroke-width="6.5" fill="none"/>',
                        label(cx, cy + r + 13.5, lab, acc)])
    return "".join([
        socket(cx, cy, r),
        f'<path d="{arc(cx,cy,rr,-135,135)}" stroke="#2b2628" stroke-width="6.5" fill="none"/>',
        f'<path d="{arc(cx,cy,rr,-135,a)}" stroke="{acc}" stroke-width="6.5" fill="none" filter="url(#glow)" opacity=".55"/>',
        f'<path d="{arc(cx,cy,rr,-135,a)}" stroke="{acc}" stroke-width="5.6" fill="none"/>',
        f'<path d="{arc(cx,cy,rr+2.4,-135,a)}" stroke="#fff" stroke-opacity=".25" stroke-width=".8" fill="none"/>',
        knob_img(cx, cy, (rr - 4.2) * 2, v, "plain", "shadow", **kk),
        knob_img(cx, cy, (rr - 4.2) * 2, v, "plain", "body", **kk),
        label(cx, cy + r + 13.5, lab, acc)])

def round_button(cx, cy, acc, lab, on, kind="stereo", text=None, r=24, pid=None):
    LAY.setdefault("buttons", []).append(dict(id=pid, x=cx, y=cy, r=r - 6, acc=acc, kind=kind, text=text or ""))
    if STATIC:
        return socket(cx, cy, r) + label(cx, cy + r + 13.5, lab, acc)
    s = [socket(cx, cy, r)]
    rb = r - 6
    if on:
        s.append(f'<circle cx="{cx}" cy="{cy}" r="{rb+2}" fill="{acc}" opacity=".35" filter="url(#glow)"/>')
        s.append(f'<circle cx="{cx}" cy="{cy}" r="{rb}" fill="{acc}" filter="url(#ds)"/>')
        s.append(f'<circle cx="{cx}" cy="{cy}" r="{rb}" fill="url(#btnshade)"/>')
        s.append(f'<circle cx="{cx}" cy="{cy}" r="{rb-1.6}" fill="none" stroke="#fff" stroke-opacity=".35" stroke-width="1"/>')
        ic = "#ffffff" if kind == "text" else "#00000066"
    else:
        s.append(f'<circle cx="{cx}" cy="{cy}" r="{rb}" fill="#1d191b" filter="url(#ds)"/>')
        s.append(f'<circle cx="{cx}" cy="{cy}" r="{rb}" fill="url(#btnshade)"/>')
        ic = acc
    if kind == "stereo":
        op = ".95" if on else ".6"
        s.append(f'<circle cx="{cx-3.6}" cy="{cy}" r="6" fill="none" stroke="{ic if not on else "#ffffff"}" stroke-opacity="{op}" stroke-width="1.4"/>'
                 f'<circle cx="{cx+3.6}" cy="{cy}" r="6" fill="none" stroke="{ic if not on else "#ffffff"}" stroke-opacity="{op}" stroke-width="1.4"/>')
    else:
        s.append(f'<text x="{cx}" y="{cy+3.6}" class="L" font-size="10" text-anchor="middle" fill="#fff5ee" opacity=".92">{text}</text>')
    s.append(label(cx, cy + r + 13.5, lab, acc))
    return "".join(s)

def box(x, y, w, h):
    return (f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="5" fill="#120f11" fill-opacity=".9"/>'
            f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="5" fill="url(#boxshade)"/>'
            f'<rect x="{x+.6}" y="{y+.6}" width="{w}" height="{h}" rx="5" fill="none" stroke="#fff" stroke-opacity=".10" stroke-width="1"/>')

def selector(cx, y, txt, acc, lab, pid=None):
    w, h = 130, 27
    x = cx - w / 2
    LAY.setdefault("selectors", []).append(dict(id=pid, x=cx, y=y, w=w, h=h, acc=acc))
    s = [box(x, y, w, h)]
    for bx, tri in ((x + 3, "M{0},{1} l-4,4 l4,4 z"), (x + w - 25, "M{0},{1} l4,4 l-4,4 z")):
        s.append(f'<rect x="{bx}" y="{y+3}" width="22" height="{h-6}" rx="3" fill="#000" fill-opacity=".25"/>'
                 f'<rect x="{bx}" y="{y+3}" width="22" height="{h-6}" rx="3" fill="url(#btnshade)" opacity=".5"/>')
        tx = bx + 13 if tri.startswith("M{0},{1} l-4") else bx + 9
        s.append(f'<path d="{tri.format(tx, y + h/2 - 4)}" fill="{acc}" opacity=".55"/>')
    if not STATIC:
        s.append(f'<text x="{cx}" y="{y+h/2+4}" class="L" font-size="11" text-anchor="middle" fill="{acc}">{txt}</text>')
    s.append(label(cx, y + h + 15, lab, acc))
    return "".join(s)

def xfade(cx, y, v, acc, l1, l2, fill=False, pid=None):
    """Boîte à curseur horizontal (balance wow/flutter… ou barre pleine)."""
    w, h = 130, 22
    x = cx - w / 2
    s = [box(x, y, w, h)]
    ix0, ix1, iy0, iy1 = x + 6, x + w - 6, y + 5, y + h - 5
    LAY.setdefault("hsliders", []).append(dict(id=pid, x0=ix0, x1=ix1, y0=iy0, y1=iy1, acc=acc, fill=fill))
    if STATIC and fill:
        s.append(f'<rect x="{ix0}" y="{iy0}" width="{ix1-ix0}" height="{iy1-iy0}" rx="2" fill="{acc}" opacity=".10"/>')
    elif fill:
        hx = ix0 + (ix1 - ix0) * v
        s.append(f'<rect x="{ix0}" y="{iy0}" width="{hx-ix0}" height="{iy1-iy0}" rx="2" fill="{acc}" opacity=".85"/>'
                 f'<rect x="{ix0}" y="{iy0}" width="{hx-ix0}" height="{(iy1-iy0)/2}" rx="2" fill="#fff" opacity=".18"/>')
    else:
        s.append(f'<path d="M{ix0},{iy1} L{(ix0+ix1)/2},{iy0+2} L{ix1},{iy1} Z" fill="{acc}" opacity=".18"/>'
                 f'<path d="M{ix0},{iy0+2} L{(ix0+ix1)/2},{iy1} L{ix1},{iy0+2} Z" fill="{acc}" opacity=".10"/>')
        hx = ix0 + (ix1 - ix0) * v
    if not STATIC:
        s.append(f'<rect x="{hx-2.6}" y="{iy0-2}" width="5.2" height="{iy1-iy0+4}" rx="2.2" fill="{acc}" filter="url(#ds2)"/>'
                 f'<rect x="{hx-2.6}" y="{iy0-2}" width="2.2" height="{iy1-iy0+4}" rx="1" fill="#fff" opacity=".45"/>')
    if l2:
        s.append(label(cx - 14, y + h + 15, l1, acc, anchor="end") + label(cx + 14, y + h + 15, l2, acc, anchor="start"))
        # symbole de fondu croisé
        s.append(f'<path d="M{cx-9},{y+h+8} C{cx-3},{y+h+8} {cx+3},{y+h+14} {cx+9},{y+h+14} M{cx-9},{y+h+14} C{cx-3},{y+h+14} {cx+3},{y+h+8} {cx+9},{y+h+8}" stroke="{acc}" stroke-width="2.4" fill="none"/>')
    else:
        s.append(label(cx, y + h + 15, l1, acc))
    return "".join(s)

def vslider(cx, y0, y1, v0, v1, acc, cut=None, pid=None):
    w = 24
    x = cx - w / 2
    s = [box(x, y0, w, y1 - y0)]
    tx0, tx1 = cx - 4.5, cx + 4.5
    ty0, ty1 = y0 + 9, y1 - 9
    LAY.setdefault("vsliders", []).append(dict(id=pid, x=cx, y0=ty0, y1=ty1, acc=acc, cut=cut is not None, cy=y1 + 11))
    s.append(f'<rect x="{tx0}" y="{ty0}" width="{tx1-tx0}" height="{ty1-ty0}" rx="2" fill="{acc}" opacity=".16"/>')
    if STATIC: return "".join(s)
    a, b = ty1 - (ty1 - ty0) * v1, ty1 - (ty1 - ty0) * v0
    s.append(f'<rect x="{tx0}" y="{a}" width="{tx1-tx0}" height="{b-a}" rx="1.5" fill="{acc}" opacity=".92"/>'
             f'<rect x="{tx0}" y="{a}" width="3" height="{b-a}" rx="1.5" fill="#fff" opacity=".28"/>')
    s.append(f'<path d="M{tx1+1},{a} l6,-4 v8 z" fill="{acc}" filter="url(#ds2)"/>'
             f'<path d="M{tx0-1},{b} l-6,-4 v8 z" fill="{acc}" filter="url(#ds2)"/>')
    if cut is not None:
        on = cut
        s.append(f'<rect x="{cx-15}" y="{y1+4}" width="30" height="14" rx="2" fill="{acc if on else "#000"}" fill-opacity="{.85 if on else .3}" stroke="{acc}" stroke-width="1" filter="url(#ds2)"/>'
                 f'<text x="{cx}" y="{y1+14.4}" class="L" font-size="8.5" text-anchor="middle" fill="{"#2a2722" if on else acc}">CUT</text>')
    return "".join(s)

def flux(cx, y, v, acc, pid=None):
    w = 74; x = cx - w / 2
    s = [f'<rect x="{x-20}" y="{y-.8}" width="12" height="1.6" rx=".8" fill="{acc}" opacity=".5"/>',
         box(x, y - 6, w, 12)]
    hx = x + 5 + (w - 10) * v
    LAY.setdefault("flux", []).append(dict(id=pid, x0=x + 5, x1=x + w - 5, y=y, acc=acc))
    if not STATIC: s.append(f'<rect x="{x+5}" y="{y-1.8}" width="{hx-x-5}" height="3.6" rx="1.8" fill="{acc}" opacity=".85"/>'
             f'<rect x="{hx-2.4}" y="{y-6}" width="4.8" height="12" rx="2" fill="#f1ece0" filter="url(#ds2)"/>')
    s.append(f'<path d="M{x+w+8},{y+1} h2 v-5 h3 v8 h3 v-5 h2" stroke="{acc}" stroke-width="1.3" fill="none" opacity=".7"/>')
    s.append(label(cx, y + 20, "FLUX", acc))
    return "".join(s)

def stem(x, y0, y1, acc="#000"):
    return (f'<rect x="{x-2.2}" y="{y0}" width="4.4" height="{y1-y0}" fill="#141113" fill-opacity=".9"/>'
            f'<rect x="{x+.9}" y="{y0}" width="1" height="{y1-y0}" fill="#fff" opacity=".08"/>')

def display(i, cx, cy, acc):
    st = f'stroke="{acc}" fill="none" stroke-linejoin="round" stroke-linecap="round"'
    rnd = random.Random(20 + i)
    if i == 0:   # forme d'onde du bruit
        d = []
        for k in range(150):
            x = cx - 66 + k * 132 / 150
            h = 5 + 6 * rnd.random() + (22 * rnd.random() if rnd.random() < 0.06 else 0)
            if k == 52: h = 32
            d.append(f"M{x:.1f},{cy-h:.1f} L{x:.1f},{cy+h*0.9:.1f}")
        return f'<path d="{" ".join(d)}" {st} stroke-width="1.1"/><rect x="{cx-66}" y="{cy-6}" width="132" height="11" fill="{acc}" opacity=".85"/>'
    if i == 1:   # wow : courbe lente
        pts = [(cx - 68 + k * 136 / 60, cy - 12 + 26 * (0.5 - 0.5 * math.cos(math.pi * k / 60))) for k in range(61)]
        return f'<path d="M' + " L".join(f"{x:.1f},{y:.1f}" for x, y in pts) + f'" {st} stroke-width="2.2"/>'
    if i == 2:   # deux lampes
        def tube(x, y, s):
            w, h = 14 * s, 44 * s
            return (f'<path d="M{x-w},{y+h/2} L{x-w},{y-h/2+w} A{w},{w} 0 0 1 {x+w},{y-h/2+w} L{x+w},{y+h/2} Z" {st} stroke-width="2"/>'
                    f'<rect x="{x-w*0.45}" y="{y-h*0.12}" width="{w*0.9}" height="{h*0.42}" rx="{w*0.4}" fill="{acc}" opacity=".18"/>'
                    f'<path d="M{x-w*0.9},{y+h/2} v6 M{x-w*0.3},{y+h/2} v7 M{x+w*0.3},{y+h/2} v7 M{x+w*0.9},{y+h/2} v6" {st} stroke-width="1.6"/>')
        return tube(cx - 10, cy - 6, 0.78) + tube(cx + 12, cy + 2, 0.78)
    if i == 3:   # sinus échantillonné et quantifié
        pts = []; steps = 70
        for k in range(steps + 1):
            t = k / steps
            ph = 2 * math.pi * (1.0 * t + 2.6 * t * t)
            yv = -math.sin(ph)
            q = 4 + int(6 * t)
            yv = round(yv * q) / q
            x = cx - 66 + t * 132
            pts.append((x, cy + 20 * yv))
        d = f"M{pts[0][0]:.1f},{pts[0][1]:.1f}"
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            d += f" L{x1:.1f},{y0:.1f} L{x1:.1f},{y1:.1f}"
        return f'<path d="{d}" {st} stroke-width="1.8"/>'
    if i == 4:   # deux cercles polygonaux
        def poly(x, y, r, n):
            return "M" + " L".join(f"{x + r*math.cos(2*math.pi*k/n):.1f},{y + r*math.sin(2*math.pi*k/n):.1f}" for k in range(n)) + "Z"
        return f'<path d="{poly(cx-14, cy, 19, 15)} {poly(cx+17, cy+1, 16, 13)}" {st} stroke-width="2"/>'
    if i == 5:   # deux pistes avec pertes
        out = ""
        for col, seed, off in (("#c9d4f7", 3, -1.5), ("#f2a03a", 7, 1.5)):
            r2 = random.Random(seed); pts = []
            for k in range(90):
                t = k / 89
                yv = 2.2 * r2.random() - 1.1 + off
                for c0, dep in ((0.42, 20), (0.58, 9), (0.70, 24)):
                    yv += dep * math.exp(-((t - c0) / 0.018) ** 2)
                yv -= 6 * t
                pts.append((cx - 66 + t * 132, cy + yv))
            out += f'<path d="M' + " L".join(f"{x:.1f},{y:.1f}" for x, y in pts) + f'" stroke="{col}" fill="none" stroke-width="1.6" stroke-linejoin="round"/>'
        return out
    return ""

# ---------------------------------------------------------------- grain + lumière
rng = np.random.default_rng(11)
g1 = Image.fromarray(np.clip(128 + 46 * rng.normal(0, 1, (H * SC, W * SC)), 0, 255).astype(np.uint8), "L").filter(ImageFilter.GaussianBlur(0.55))
g2 = Image.fromarray(np.clip(128 + 30 * rng.normal(0, 1, (H * SC // 6, W * SC // 6)), 0, 255).astype(np.uint8), "L").resize((W * SC, H * SC), Image.BICUBIC).filter(ImageFilter.GaussianBlur(3))
GRAIN = b64(Image.blend(g1, g2, 0.22).convert("RGB"))

def surf(x, y, w, h, grain=0.55, blend="soft-light", rx=0):
    return (f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="url(#light45)"/>'
            f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="url(#satin)"/>'
            f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="url(#grainp)" style="mix-blend-mode:{blend}" opacity="{grain}"/>')

defs = f"""<defs>
 <pattern id="grainp" patternUnits="userSpaceOnUse" width="{W}" height="{H}"><image href="{GRAIN}" width="{W}" height="{H}"/></pattern>
 <linearGradient id="light45" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="{H}" y2="{H}"><stop offset="0" stop-color="#fff" stop-opacity=".15"/><stop offset=".45" stop-color="#fff" stop-opacity="0"/><stop offset=".55" stop-color="#000" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity=".22"/></linearGradient>
 <linearGradient id="satin" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="{H}" y2="{H}"><stop offset=".30" stop-color="#fff" stop-opacity="0"/><stop offset=".38" stop-color="#fff" stop-opacity=".06"/><stop offset=".46" stop-color="#fff" stop-opacity="0"/></linearGradient>
 <linearGradient id="hdr" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#efe6cd"/><stop offset="1" stop-color="#e0d4b5"/></linearGradient>
 <linearGradient id="strip" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ece2c7"/><stop offset=".7" stop-color="#e5dabd"/><stop offset="1" stop-color="#d6caab"/></linearGradient>
 <linearGradient id="castdown" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#000" stop-opacity=".55"/><stop offset="1" stop-color="#000" stop-opacity="0"/></linearGradient>
 <linearGradient id="wellshade" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#000" stop-opacity=".55"/><stop offset=".5" stop-color="#000" stop-opacity="0"/><stop offset="1" stop-color="#fff" stop-opacity=".05"/></linearGradient>
 <linearGradient id="boxshade" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#000" stop-opacity=".55"/><stop offset=".3" stop-color="#000" stop-opacity="0"/><stop offset="1" stop-color="#fff" stop-opacity=".04"/></linearGradient>
 <radialGradient id="btnshade" cx=".35" cy=".3" r=".8"><stop offset="0" stop-color="#fff" stop-opacity=".22"/><stop offset=".6" stop-color="#fff" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity=".35"/></radialGradient>
 <radialGradient id="capwhite" cx=".35" cy=".3" r=".9"><stop offset="0" stop-color="#ffffff"/><stop offset=".7" stop-color="#d9d6cf"/><stop offset="1" stop-color="#a8a49a"/></radialGradient>
 <linearGradient id="fader" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#8d8778"/><stop offset=".45" stop-color="#f4efe3"/><stop offset=".55" stop-color="#d8d1c0"/><stop offset="1" stop-color="#7d7768"/></linearGradient>
 <linearGradient id="bezel" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#5a5a5a"/><stop offset=".5" stop-color="#1c1c1c"/><stop offset="1" stop-color="#0a0a0a"/></linearGradient>
 <linearGradient id="dispbg" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#131216"/><stop offset=".5" stop-color="#1d1c22"/><stop offset="1" stop-color="#1c181b"/></linearGradient>
 <linearGradient id="capcyl" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#cfc8b6"/><stop offset=".22" stop-color="#f7f3ea"/><stop offset=".45" stop-color="#e3dccb"/><stop offset=".55" stop-color="#d6cfbd"/><stop offset=".8" stop-color="#bdb5a2"/><stop offset="1" stop-color="#8e8676"/></linearGradient>
 <linearGradient id="capvert" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".35"/><stop offset=".25" stop-color="#fff" stop-opacity="0"/><stop offset=".8" stop-color="#000" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity=".3"/></linearGradient>
 <filter id="glow" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="2.4"/></filter>
 <filter id="soft1"><feGaussianBlur stdDeviation=".6"/></filter>
 <filter id="ds" x="-50%" y="-50%" width="200%" height="200%"><feDropShadow dx="1.8" dy="1.8" stdDeviation="1.6" flood-color="#000" flood-opacity=".6"/></filter>
 <filter id="ds2" x="-80%" y="-80%" width="260%" height="260%"><feDropShadow dx="1.2" dy="1.2" stdDeviation="1" flood-color="#000" flood-opacity=".55"/></filter>
 <filter id="cardsh" x="-10%" y="-10%" width="125%" height="125%"><feDropShadow dx="3" dy="3" stdDeviation="3.2" flood-color="#000" flood-opacity=".7"/></filter>
</defs>"""

g = []
# fond général (entre les cartes)
g.append(f'<rect x="0" y="50" width="{W}" height="{YS0-50+2}" fill="#1c181b"/>')
g.append(surf(0, YD1, W, YS0 - YD1 + 2, 0.8, "overlay"))
g.append(f'<rect x="0" y="{YD0}" width="{W}" height="{YD1-YD0+6}" fill="url(#dispbg)"/>')
g.append(surf(0, YD0, W, YD1 - YD0 + 6, 0.7, "overlay"))
for i, (nm, acc, top, bot) in enumerate(MODS):
    x0 = M + i * (CW + GAP); cx = x0 + CW / 2
    LAY.setdefault("displays", []).append(dict(x=cx, y=(YD0 + YD1) / 2 + 2, acc=acc))
    if not STATIC:
        g.append(f'<g filter="url(#glow)" opacity=".55">{display(i, cx, (YD0 + YD1) / 2 + 2, acc)}</g>{display(i, cx, (YD0 + YD1) / 2 + 2, acc)}')
for i, (nm, acc, top, bot) in enumerate(MODS):
    x0 = M + i * (CW + GAP); cx = x0 + CW / 2
    g.append(f'<linearGradient id="c{i}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{top}"/><stop offset=".55" stop-color="{top}" stop-opacity=".92"/><stop offset="1" stop-color="{bot}"/></linearGradient>')
    g.append(f'<rect x="{x0}" y="{Y0}" width="{CW}" height="{CH}" rx="11" fill="{bot}" filter="url(#cardsh)"/>')
    g.append(f'<rect x="{x0}" y="{Y0}" width="{CW}" height="{CH}" rx="11" fill="url(#c{i})"/>')
    g.append(surf(x0, Y0, CW, CH, 0.75, "overlay", 11))
    g.append(f'<rect x="{x0+.7}" y="{Y0+.7}" width="{CW-1.4}" height="{CH-1.4}" rx="10.5" fill="none" stroke="#fff" stroke-opacity=".09" stroke-width="1"/>')
    L, R = cx - 33, cx + 34
    r1, r2 = Y0 + 99, Y0 + 176
    LAY.setdefault("cards", []).append(dict(x=x0, y=Y0, w=CW, h=CH, acc=acc, name=nm))
    if i == 0:
        g.append(selector(cx, Y0 + 12, "VINYL 2", acc, "TYPE", pid="noiseType"))
        g += [ring_knob(L, r1, .08, acc, "TONE", pid="noiseTone"), round_button(R, r1, acc, "ROUTING", True, "text", "POST", pid="noisePost"),
              ring_knob(L, r2, 0.0, acc, "FOLLOW", pid="noiseFollow"), ring_knob(R, r2, .28, acc, "DUCK", pid="noiseDuck")]
    elif i == 1:
        g.append(stem(L, Y0 + 63, r1 - 22) + stem(R, Y0 + 63, r1 - 22) + stem(L, r1 + 36, r2 - 22))
        g.append(xfade(cx, Y0 + 14, .07, acc, "WOW", "FLUTTER", pid="wobBalance"))
        g += [ring_knob(L, r1, .45, acc, "RATE", pid="wowRate"), ring_knob(R, r1, .2, acc, "RATE", pid="flutterRate"),
              round_button(L, r2, acc, "STEREO", False, pid="wobStereo"), ring_knob(R, r2, .75, acc, "MIX", pid="wobMix")]
    elif i == 2:
        g.append(selector(cx, Y0 + 12, "TUBEPAIR", acc, "TYPE", pid="distType"))
        g.append(vslider(L, Y0 + 70, Y0 + 198, .08, .86, acc, pid="dist"))
        g.append(label(L, Y0 + 212, "FOCUS", acc))
        g.append(ring_knob(R, Y0 + 138, .62, acc, "MIX", pid="distMix"))
    elif i == 3:
        g.append(xfade(cx, Y0 + 14, .27, acc, "RATE", "BITS", pid="digBalance"))
        g.append(vslider(L, Y0 + 68, Y0 + 178, .1, .88, acc, cut=True, pid="dig"))
        g.append(label(L, Y0 + 212, "FOCUS", acc))
        g += [ring_knob(R, r1, .3, acc, "SMOOTH", pid="digSmooth"), ring_knob(R, r2, .68, acc, "MIX", pid="digMix")]
    elif i == 4:
        g.append(xfade(cx, Y0 + 14, .92, acc, "DECAY", None, fill=True, pid="spaceDecay"))
        g.append(vslider(L, Y0 + 68, Y0 + 198, 0.0, .97, acc, pid="space"))
        g.append(label(L, Y0 + 212, "FOCUS", acc))
        g += [ring_knob(R, r1, .05, acc, "PREDELAY", pid="spacePredelay"), round_button(R, r2, acc, "STEREO", True, pid="spaceStereo")]
    elif i == 5:
        g.append(stem(L, Y0 + 63, r1 - 22) + stem(R, Y0 + 63, r1 - 22))
        g.append(xfade(cx, Y0 + 14, .27, acc, "WEAR", "FLUTTER", pid="magBalance"))
        g += [round_button(L, r1, acc, "STEREO", True, pid="magStereo"), ring_knob(R, r1, .42, acc, "RATE", pid="magRate"),
              ring_knob(cx, r2, .35, acc, "DROPOUTS", pid="magDropouts")]
    g.append(flux(cx, Y0 + 244, .55 if i != 2 else .4, acc, pid=["noiseFlux", "wobFlux", "distFlux", "digFlux", "spaceFlux", "magFlux"][i]))

# ---------------------------------------------------------------- bandeau crème + gros potards
g.append(f'<rect x="0" y="{YS0}" width="{W}" height="{YS1-YS0}" fill="url(#strip)"/>')
g.append(surf(0, YS0, W, YS1 - YS0, 0.6))
g.append(f'<rect x="0" y="{YS0}" width="{W}" height="1.5" fill="#fff" opacity=".6"/>')
g.append(f'<rect x="0" y="{YS0}" width="{W}" height="7" fill="url(#castdown)" opacity=".35"/>')
vals = [.62, .55, .72, .58, .66, .5]
for i, (nm, acc, top, bot) in enumerate(MODS):
    x0 = M + i * (CW + GAP); cx = x0 + CW / 2
    ky = YS0 + 62
    # interrupteur du module (LED)
    LAY.setdefault("big", []).append(dict(id=["noise", "wobble", "distort", "digital", "space", "magnetic"][i], x=cx, y=ky, led=(x0 + 12, YS0 + 14), acc=acc))
    g.append(f'<circle cx="{x0+12}" cy="{YS0+14}" r="7.4" fill="url(#bezel)" filter="url(#ds2)"/>'
             + (f'<circle cx="{x0+12}" cy="{YS0+14}" r="5.3" fill="#2a2622"/><circle cx="{x0+12}" cy="{YS0+14}" r="5.3" fill="url(#btnshade)"/>' if STATIC else '') +
             f'' if STATIC else '')
    if not STATIC: g.append(f'<circle cx="{x0+12}" cy="{YS0+14}" r="7.4" fill="url(#bezel)" filter="url(#ds2)"/>'
             f'<circle cx="{x0+12}" cy="{YS0+14}" r="5.3" fill="{acc}"/>'
             f'<circle cx="{x0+12}" cy="{YS0+14}" r="9" fill="{acc}" opacity=".3" filter="url(#glow)"/>'
             f'<circle cx="{x0+10.6}" cy="{YS0+12.6}" r="1.6" fill="#fff" opacity=".75"/>')
    a = -135 + 270 * vals[i]
    kk = dict(strength=0.85, offset=0.085, blur=0.085, ao=0.6)
    ac2 = acc if i not in (3, 5) else {3: "#e6e0a6", 5: "#bcd0f6"}[i]
    g.append(bar_img(cx, ky, 76, vals[i], "shadow", **kk))
    g.append(f'<path d="{arc(cx,ky,40.5,-135,135)}" stroke="#23252c" stroke-width="6.5" fill="none"/>')
    g.append(f'<path d="{arc(cx,ky,40.5,-135,135)}" stroke="#fff" stroke-opacity=".12" stroke-width="1" fill="none" transform="translate(.7,.7)"/>')
    if not STATIC:
        g.append(f'<path d="{arc(cx,ky,40.5,-135,a)}" stroke="{ac2}" stroke-width="7" fill="none" filter="url(#glow)" opacity=".55"/>')
        g.append(f'<path d="{arc(cx,ky,40.5,-135,a)}" stroke="{ac2}" stroke-width="4.2" fill="none"/>')
        g.append(f'<path d="{arc(cx,ky,40.5,-135,a)}" stroke="#fff" stroke-opacity=".6" stroke-width="1.4" fill="none"/>')
    g.append(bar_img(cx, ky, 76, vals[i], "body", **kk))
    g.append(f'<text x="{cx}" y="{YS0+130}" class="big">{nm}</text>')

# ---------------------------------------------------------------- master (v1, d'après la capture)
EQC = "#aec2e2"
g.append(f'<rect x="0" y="{YM0}" width="{W}" height="{H-YM0}" fill="#141315"/>')
mh = H - YM0
def panel(x0, x1):
    return (f'<rect x="{x0}" y="{YM0+3}" width="{x1-x0}" height="{mh-3}" rx="6" fill="#222125" filter="url(#ds2)"/>'
            + surf(x0, YM0 + 3, x1 - x0, mh - 3, 0.8, "overlay", 6)
            + f'<rect x="{x0+.6}" y="{YM0+3.6}" width="{x1-x0-1.2}" height="{mh-4}" rx="6" fill="none" stroke="#fff" stroke-opacity=".07" stroke-width="1"/>')
g.append(panel(2, 162) + panel(166, W - 2))
g.append(f'<rect x="0" y="{YM0}" width="{W}" height="7" fill="url(#castdown)"/>')
my = YM0 + mh / 2 - 6
def vlab(x, txt, y=None, ly=16):
    y = y if y is not None else YM0 + mh - 14
    return (f'<text transform="translate({x},{y}) rotate(-90)" class="L" font-size="11" letter-spacing="1.5" fill="#8d8b90">{txt}</text>'
            f'<rect x="{x+7}" y="{YM0+ly}" width="1.4" height="{mh-ly-12}" fill="#4a494e"/>')
def mknob(cx, v, lab, r=15, pid=None):
    a = -135 + 270 * v
    kk = dict(strength=0.9, offset=0.1, blur=0.09, ao=0.65)
    LAY.setdefault("knobs", []).append(dict(id=pid, x=cx, y=my, r=r, acc=EQC, kind="master"))
    if STATIC:
        return "".join([f'<path d="{arc(cx,my,r+4.5,-135,135)}" stroke="#3d3c41" stroke-width="1.8" fill="none"/>',
                        label(cx, my + r + 19, lab, "#c4c2c8", 10.5)])
    return "".join([knob_img(cx, my, r * 2, v, "plain", "shadow", **kk),
                    f'<path d="{arc(cx,my,r+4.5,-135,135)}" stroke="#3d3c41" stroke-width="1.8" fill="none"/>',
                    f'<path d="{arc(cx,my,r+4.5,-135,a)}" stroke="{EQC}" stroke-width="2.2" fill="none"/>',
                    f'<path d="{arc(cx,my,r+4.5,-135,a)}" stroke="{EQC}" stroke-width="3" fill="none" filter="url(#glow)" opacity=".5"/>',
                    knob_img(cx, my, r * 2, v, "plain", "body", **kk),
                    label(cx, my + r + 19, lab, "#c4c2c8", 10.5)])
def modes(x, y, top_on, icons):
    w, h = 30, 18
    s2 = [f'<rect x="{x-2}" y="{y-2}" width="{w+4}" height="{2*h+5}" rx="5" fill="#0d0c0e"/>']
    for k in range(2):
        on = (k == 0) == top_on
        yy = y + k * (h + 1)
        s2.append(f'<rect x="{x}" y="{yy}" width="{w}" height="{h}" rx="3.5" fill="{"#8e9ab0" if on else "#38373c"}"/>'
                  f'<rect x="{x}" y="{yy}" width="{w}" height="{h}" rx="3.5" fill="url(#btnshade)" opacity=".6"/>'
                  f'<path d="{icons[k].format(x=x, y=yy)}" stroke="{"#ffffff" if on else "#76757b"}" stroke-width="1.8" fill="none" stroke-linecap="round"/>')
    s2.append(label(x + w / 2, y + 2 * h + 15, "MODE", "#8d8b90", 8.5))
    return "".join(s2)
# IN
g.append(vlab(18, "IN"))
g.append(mknob(96, .5, "GAIN", pid="inputGain"))
# EQ
LAY["eqLed"] = dict(x=174, y=YM0 + 12, w=14, h=14)
g.append(f'<rect x="172.5" y="{YM0+10.5}" width="17" height="17" rx="4" fill="#0d0c0e"/>')
if not STATIC:
    g.append(f'<rect x="174" y="{YM0+12}" width="14" height="14" rx="3" fill="{EQC}" filter="url(#glow)" opacity=".8"/>'
             f'<rect x="174" y="{YM0+12}" width="14" height="14" rx="3" fill="#cfe2ff" stroke="#fff" stroke-opacity=".6" stroke-width=".8"/>'
             f'<rect x="176" y="{YM0+13.5}" width="10" height="4.5" rx="2" fill="#fff" opacity=".55"/>')
g.append(vlab(186, "EQ", ly=12))
lo_icons = ["M{x}+0,0", ""]
g.append(modes(250, my - 18, False, ["M%s" % "{x}", ""]) if False else "")
def icon_curve(kind):
    if kind == "soft_hp":  return "M{x}+6,{y}+13 Q{x}+11,{y}+5 {x}+24,{y}+5"
    if kind == "hard_hp":  return "M{x}+6,{y}+13 C{x}+9,{y}+5 {x}+11,{y}+6 {x}+15,{y}+9 S{x}+20,{y}+10 {x}+24,{y}+10"
    if kind == "soft_lp":  return "M{x}+6,{y}+5 Q{x}+19,{y}+5 {x}+24,{y}+13"
    if kind == "hard_lp":  return "M{x}+6,{y}+6 L{x}+18,{y}+6 L{x}+24,{y}+13"
    if kind == "tilt":     return "M{x}+6,{y}+13 C{x}+13,{y}+13 {x}+17,{y}+5 {x}+24,{y}+5"
    if kind == "mid":      return "M{x}+6,{y}+12 Q{x}+15,{y}+3 {x}+24,{y}+12"
def fmt(p, x, y):
    import re as _re
    p = p.replace("{x}", str(x)).replace("{y}", str(y))
    return _re.sub(r"(-?[\d.]+)\+(-?[\d.]+)", lambda m: f"{float(m.group(1))+float(m.group(2)):.1f}", p)
def modes2(x, y, top_on, k1, k2, pid=None):
    w, h = 30, 18
    s2 = [f'<rect x="{x-2}" y="{y-2}" width="{w+4}" height="{2*h+5}" rx="5" fill="#0d0c0e"/>']
    LAY.setdefault("modes", []).append(dict(id=pid, x=x, y=y, w=w, h=h, icons=[k1, k2],
                                            paths=[fmt(icon_curve(k1), 0, 0), fmt(icon_curve(k2), 0, 0)]))
    for k, kind in enumerate((k1, k2) if not STATIC else ()):
        on = (k == 0) == top_on
        yy = y + k * (h + 1)
        s2.append(f'<rect x="{x}" y="{yy}" width="{w}" height="{h}" rx="3.5" fill="{"#8e9ab0" if on else "#38373c"}"/>'
                  f'<rect x="{x}" y="{yy}" width="{w}" height="{h}" rx="3.5" fill="url(#btnshade)" opacity=".6"/>'
                  f'<path d="{fmt(icon_curve(kind), x, yy)}" stroke="{"#ffffff" if on else "#76757b"}" stroke-width="1.8" fill="none" stroke-linecap="round"/>')
    s2.append(label(x + w / 2, y + 2 * h + 15, "MODE", "#8d8b90", 8.5))
    return "".join(s2)
g.append(modes2(232, my - 19, False, "soft_hp", "hard_hp", pid="lowHard"))
# CUT
bx0, bx1, by = 272, 460, my - 19
g.append(box(bx0, by, bx1 - bx0, 39))
tx0, tx1 = bx0 + 12, bx1 - 12
g.append(f'<rect x="{tx0}" y="{my-6}" width="{tx1-tx0}" height="12" rx="2" fill="none" stroke="#3b3b42" stroke-width="1"/>')
c0, c1 = tx0 + 26, tx1 - 22
LAY["cut"] = dict(x0=tx0 + 1, x1=tx1 - 1, y=my)
if not STATIC: g.append(f'<rect x="{c0}" y="{my-5}" width="{c1-c0}" height="10" fill="{EQC}" opacity=".95"/>'
         f'<rect x="{c0}" y="{my-5}" width="{c1-c0}" height="3" fill="#fff" opacity=".35"/>'
         f'<path d="M{c0},{my+6} l-5,8 h10 z" fill="{EQC}" filter="url(#ds2)"/>'
         f'<path d="M{c1},{my-6} l-5,-8 h10 z" fill="{EQC}" filter="url(#ds2)"/>')
g.append(label((bx0 + bx1) / 2, my + 34, "CUT", "#c4c2c8", 10.5))
g.append(modes2(466, my - 19, True, "soft_lp", "hard_lp", pid="highHard"))
# TONE
g.append(mknob(566, .62, "TONE", pid="tone"))
g.append(f'<rect x="590" y="{my}" width="5" height="1.6" fill="#6d6c72"/>')
g.append(modes2(600, my - 19, True, "tilt", "mid", pid="toneMid"))
# OUT
g.append(vlab(700, "OUT"))
g.append(mknob(790, .55, "WIDTH", pid="width"))
g.append(mknob(890, .5, "GAIN", pid="outputGain"))

# ---------------------------------------------------------------- en-tête
hdr = [f'<rect x="0" y="0" width="{W}" height="50" fill="url(#hdr)"/>', surf(0, 0, W, 50, 0.6),
       f'<rect x="0" y="49" width="{W}" height="1.2" fill="#000" opacity=".5"/>',
       f'<rect x="0" y="50" width="{W}" height="12" fill="url(#castdown)"/>',
       f'<text x="20" y="35" class="name">{NAME}</text>']
sx = 20 + len(NAME) * 17.8 + 10
hdr.append(f'<text x="{sx}" y="23" class="sub">LO-FI</text><text x="{sx}" y="35" class="sub">COLOR</text>')
hdr.append(f'<rect x="{sx+52}" y="13" width="1.4" height="25" fill="#1e1c18" opacity=".6"/>')
lw = 96; lh = lw * 236 / 2510
hdr.append(f'<svg x="{sx+62}" y="{25.5-lh/2}" width="{lw}" height="{lh}" viewBox="245 382 2510 236">{logo_inner}</svg>')
hdr.append(f'<rect x="345" y="11" width="290" height="28" rx="14" fill="#151315" filter="url(#ds2)"/>'
           f'<rect x="345" y="11" width="290" height="28" rx="14" fill="url(#boxshade)"/>'
           f'<rect x="345.6" y="11.6" width="290" height="28" rx="14" fill="none" stroke="#fff" stroke-opacity=".35" stroke-width="1"/>'
           f'<path d="M366,25 l5,-4 v8 z M380,25 l-5,-4 v8 z" fill="#e9e1cc" opacity=".75"/>'
           + ('' if STATIC else f'<text x="490" y="29.8" class="preset" text-anchor="middle" style="fill:#efe8d6">Faded Polaroid</text>') +
           f''
           f'<text x="618" y="29.8" class="preset" text-anchor="end" style="fill:#efe8d6" opacity=".8">SAVE</text>')
# panneau MAGNITUDE encastré
px0, py0, pw, ph = 690, 4, 230, 43
hdr.append(f'<rect x="{px0}" y="{py0}" width="{pw}" height="{ph}" rx="7" fill="#d6ccb1"/>'
           f'<rect x="{px0}" y="{py0}" width="{pw}" height="{ph}" rx="7" fill="url(#boxshade)" opacity=".55"/>'
           f'<rect x="{px0+.7}" y="{py0+.7}" width="{pw}" height="{ph}" rx="7" fill="none" stroke="#fff" stroke-opacity=".55" stroke-width="1"/>')
sy = py0 + 15; sx0, sx1 = px0 + 16, px0 + pw - 16
mv = 0.86
hx = sx0 + (sx1 - sx0) * mv
LAY["magnitude"] = dict(x0=sx0, x1=sx1, y=sy)
LAY["pill"] = dict(x=345, y=11, w=290, h=28)
LAY["menu"] = dict(x=925, y=10, w=28, h=30)
hdr.append(f'<rect x="{sx0}" y="{sy-4}" width="{sx1-sx0}" height="8" rx="4" fill="#15161b"/>'
           f'<rect x="{sx0+.6}" y="{sy-3.4}" width="{sx1-sx0}" height="8" rx="4" fill="none" stroke="#fff" stroke-opacity=".5" stroke-width=".8"/>')
if not STATIC: hdr.append(f'<rect x="{sx0+2}" y="{sy-2}" width="{hx-sx0-2}" height="4" rx="2" fill="#9fc2ff" filter="url(#glow)" opacity=".9"/>'
           f'<rect x="{sx0+2}" y="{sy-2}" width="{hx-sx0-2}" height="4" rx="2" fill="#a9c8ff"/>'
           f'<rect x="{sx0+3}" y="{sy-1.1}" width="{hx-sx0-4}" height="1.6" rx=".8" fill="#ffffff" opacity=".9"/>')
hdr.append(f'<text x="{(sx0+sx1)/2 - 8}" y="{py0+ph-6}" class="L" font-size="11" text-anchor="middle" letter-spacing="2.2" fill="#fff" opacity=".55" transform="translate(.6,.6)">MAGNITUDE</text>'
           f'<text x="{(sx0+sx1)/2 - 8}" y="{py0+ph-6}" class="L" font-size="11" text-anchor="middle" letter-spacing="2.2" fill="#7a6f5e">MAGNITUDE</text>')
cw, chh = 16, 30
if not STATIC: hdr.append(f'<rect x="{hx-cw/2}" y="{sy-chh/2+2}" width="{cw}" height="{chh}" rx="5" fill="#000" opacity=".45" filter="url(#ds)" transform="translate(1.5,1.5)"/>'
           f'<rect x="{hx-cw/2}" y="{sy-chh/2+2}" width="{cw}" height="{chh}" rx="5" fill="url(#capcyl)"/>'
           f'<rect x="{hx-cw/2}" y="{sy-chh/2+2}" width="{cw}" height="{chh}" rx="5" fill="url(#capvert)"/>'
           f'<rect x="{hx-1}" y="{sy-chh/2+3.5}" width="2" height="{chh-3}" rx="1" fill="#1e1b17"/>'
           f'<rect x="{hx+1}" y="{sy-chh/2+3.5}" width=".8" height="{chh-3}" fill="#fff" opacity=".55"/>'
           f'<rect x="{hx-cw/2+.5}" y="{sy-chh/2+2.5}" width="{cw-1}" height="{chh-1}" rx="4.5" fill="none" stroke="#fff" stroke-opacity=".5" stroke-width=".7"/>')
hdr.append(f'<path d="M931,18 h16 M931,26 h16 M931,34 h16" stroke="#2a2620" stroke-width="1.6"/>')

svg = f"""<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">
{defs}
<style>
 text{{font-family:Poppins;}}
 .L{{font-weight:600;letter-spacing:.5px}}
 .big{{font-size:13.5px;font-weight:600;text-anchor:middle;letter-spacing:1.6px;fill:#24211b}}
 .name{{font-size:28px;font-weight:700;fill:#24211b;letter-spacing:.5px}}
 .sub{{font-size:10.5px;font-weight:600;fill:#24211b;letter-spacing:.6px}}
 .preset{{font-size:11.5px;font-weight:500;fill:#24211b}}
 .mag{{font-size:10.5px;font-weight:600;fill:#24211b;letter-spacing:1.2px;text-anchor:end}}
</style>
<rect width="{W}" height="{H}" fill="#1c181b"/>
{"".join(g)}
{"".join(hdr)}
</svg>"""
html = f"<html><body style='margin:0;background:#111'>{svg}</body></html>"
import json
ROOT = HERE.parent
with sync_playwright() as p:
    b = p.chromium.launch(executable_path="/usr/bin/google-chrome")
    pg = b.new_page(viewport={"width": W, "height": H}, device_scale_factor=SC)
    pg.set_content(html); pg.wait_for_timeout(400)
    tmp = HERE / "_bg.png"
    pg.screenshot(path=str(tmp), clip={"x": 0, "y": 0, "width": W, "height": H})
    b.close()
img = Image.open(tmp).convert("RGB"); tmp.unlink()
if STATIC:
    img.save(ROOT / "background.jpg", quality=92, subsampling=0, optimize=True)
    LAY["size"] = dict(w=W, h=H)
    (HERE / "layout.json").write_text(json.dumps(LAY, indent=1))
    print("background.jpg", img.size)
else:
    img.save(ROOT / "design" / "preview_full.png"); print("design/preview_full.png", img.size)
