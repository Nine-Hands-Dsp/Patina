# PATINA (NINE HANDS | DSP) - notice PDF en francais, illustree avec le rendu reel du plugin (tools/render).
# Usage : python3 tools/manual.py [<dossier des captures (tools/render)>] <fichier PDF de sortie>
#   avec captures : recompose les images et les copie dans tools/manual_assets/ ;
#   sans captures : reprend les images composees de tools/manual_assets/.
# Version lue dans CMakeLists.txt. Couverture « minimale » (gabarit fixe commun a toutes les notices NINE HANDS | DSP).
import os, re, sys, json, shutil, subprocess
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (BaseDocTemplate, PageTemplate, NextPageTemplate, Frame, Paragraph, Spacer, Image as RLImage,
                                Table, TableStyle, PageBreak, KeepTogether)
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VERSION = re.search(r"project\s*\(\s*\w+\s+VERSION\s+([0-9.]+)", open(os.path.join(ROOT, "CMakeLists.txt")).read()).group(1)
SHOTS = sys.argv[1] if len(sys.argv) > 2 else None
OUT = sys.argv[-1] if len(sys.argv) > 1 else os.path.join(ROOT, "docs", "Patina_Notice_FR_v" + VERSION + ".pdf")
TMP = os.path.dirname(os.path.abspath(OUT))
FONTS = os.path.join(ROOT, "assets", "fonts")
ASSETS = os.path.join(ROOT, "tools", "manual_assets")
LOGO_PNG = os.path.join(ROOT, "tools", "_logo_white.png")      # rendu Chromium du SVG officiel

for n, f in (("Pop", "Poppins-Regular"), ("PopM", "Poppins-Medium"), ("PopB", "Poppins-Bold"), ("Title", "BarlowCondensed-ExtraBold")):
    pdfmetrics.registerFont(TTFont(n, os.path.join(FONTS, f + ".ttf")))

ACC = colors.HexColor("#F8502A"); ACC_L = colors.HexColor("#FFB49E")      # rouge-orange du module NOISE
ACC_T = colors.HexColor("#C2381A")                                         # rouge fonce lisible sur fond blanc
DARK = colors.HexColor("#1C1A18"); GREY = colors.HexColor("#68625A"); LIGHT = colors.HexColor("#FBEDE6")
LAY = json.load(open(os.path.join(ROOT, "tools", "layout.json")))

NAMES = ["pt_annotated.png", "pt_vhs.png", "pt_off.png", "pt_glow.png", "pt_bar.png", "pt_cover.png", "pt_displays.png"]
if SHOTS:
    def shot(name): return Image.open(os.path.join(SHOTS, name)).convert("RGB")
    src = shot("pt_default.png")
    k = src.width / 960.0
    cards = [c["x"] for c in LAY["cards"]]
    marks = [(1, 812, 34), (2, 470, 25), (3, 939, 48), (4, 18, 62)] + [(5 + i, cards[i] + 14, 142) for i in range(6)] + \
            [(11, 22, 372), (12, 30, 430), (13, 20, 576), (14, 210, 572), (15, 704, 576)]
    ann = src.copy(); dr = ImageDraw.Draw(ann)
    fnt = ImageFont.truetype(os.path.join(FONTS, "Poppins-Bold.ttf"), int(13 * k))
    for n, x, y in marks:
        cx, cy, r = x * k, y * k, 11 * k
        dr.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(255, 255, 255), outline=(248, 80, 42), width=int(2 * k))
        dr.text((cx, cy + 1), str(n), font=fnt, fill=(28, 26, 24), anchor="mm")
    ann.resize((1920, 1300), Image.LANCZOS).save(os.path.join(TMP, NAMES[0]))
    gap = 18
    def strip(parts, path, bg=(255, 255, 255), vertical=False):
        if vertical:
            s = Image.new("RGB", (max(p.width for p in parts), sum(p.height for p in parts) + gap * (len(parts) - 1)), bg); y = 0
            for p in parts: s.paste(p, (0, y)); y += p.height + gap
        else:
            s = Image.new("RGB", (sum(p.width for p in parts) + gap * (len(parts) - 1), max(p.height for p in parts)), bg); x = 0
            for p in parts: s.paste(p, (x, 0)); x += p.width + gap
        s.save(path); return path
    def crop_u(im, box): return im.crop(tuple(int(round(v * k)) for v in box))
    shot("pt_vhs.png").save(os.path.join(TMP, NAMES[1]))
    crop_u(shot("pt_off.png"), (480, 120, 960, 420)).save(os.path.join(TMP, NAMES[2]))
    box_gl = (0, 414, 480, 560)
    strip([crop_u(shot(n), box_gl) for n in ("pt_glow_25.png", "pt_glow_50.png", "pt_default.png")], os.path.join(TMP, NAMES[3]), vertical=True)
    p_ = LAY["pill"]
    box_bar = (p_["x"] - 8, p_["y"] - 6, p_["x"] + p_["w"] + 8, p_["y"] + p_["h"] + 6)
    strip([crop_u(shot(n), box_bar) for n in ("pt_default.png", "pt_status.png")], os.path.join(TMP, NAMES[4]), vertical=True)
    crop_u(shot("pt_vhs.png"), (0, 50, 960, 126)).save(os.path.join(TMP, NAMES[6]))

    # ---------- couverture : l'interface (coins arrondis), reflet au sol, halo tres doux de la couleur d'accent ----------
    cut = src.resize((1600, 1083), Image.LANCZOS).convert("RGBA")
    m = Image.new("L", cut.size, 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, cut.width - 1, cut.height - 1), radius=26, fill=255)
    cut.putalpha(m)
    cw, ch = cut.size
    pad = int(cw * 0.16)
    canvas = Image.new("RGBA", (cw + 2 * pad, int(ch * 1.30) + pad), (0, 0, 0, 255))
    yy, xx = np.mgrid[0:canvas.height, 0:canvas.width].astype(np.float64)
    gcx, gcy = canvas.width / 2, pad + ch * 0.45
    glow = np.exp(-(((xx - gcx) / (cw * 0.62)) ** 2 + ((yy - gcy) / (ch * 0.55)) ** 2)) * 26
    edge = np.clip(np.minimum.reduce([xx, canvas.width - 1 - xx, yy, canvas.height - 1 - yy]) / (pad * 0.9), 0, 1)
    glow *= edge ** 2
    halo = np.dstack([glow * 1.0, glow * 0.32, glow * 0.17, np.full_like(glow, 255)]).astype(np.uint8)
    canvas = Image.alpha_composite(canvas, Image.fromarray(halo, "RGBA"))
    refl = cut.transpose(Image.FLIP_TOP_BOTTOM)
    ra = np.array(refl).astype(np.float64)
    fade = np.clip(1 - np.arange(refl.height) / (refl.height * 0.22), 0, 1) ** 1.6 * 0.22
    ra[..., 3] *= fade[:, None]
    canvas.alpha_composite(Image.fromarray(ra.astype(np.uint8), "RGBA"), (pad, pad + ch + 6))
    canvas.alpha_composite(cut, (pad, pad))
    canvas = canvas.crop((0, 0, canvas.width, pad + int(ch * 1.20)))
    canvas.convert("RGB").save(os.path.join(TMP, NAMES[5]))
    os.makedirs(ASSETS, exist_ok=True)
    for n in NAMES: shutil.copy(os.path.join(TMP, n), os.path.join(ASSETS, n))
annotated, vhs_img, off_img, glow_img, bar_img, cover, disp_img = [os.path.join(ASSETS, n) for n in NAMES]

def img(path, width):
    im = Image.open(path); h = width * im.height / im.width
    return RLImage(path, width=width, height=h)

st = {
    "h1": ParagraphStyle("h1", fontName="PopB", fontSize=20, leading=24, textColor=ACC_T, spaceAfter=8, spaceBefore=4, keepWithNext=1),
    "h2": ParagraphStyle("h2", fontName="PopM", fontSize=13, leading=17, textColor=DARK, spaceAfter=4, spaceBefore=10, keepWithNext=1),
    "p": ParagraphStyle("p", fontName="Pop", fontSize=9.6, leading=14, textColor=DARK, spaceAfter=5),
    "tip": ParagraphStyle("tip", fontName="Pop", fontSize=9.2, leading=13, textColor=DARK, spaceAfter=4),
    "small": ParagraphStyle("small", fontName="Pop", fontSize=8.2, leading=11.5, textColor=GREY, spaceAfter=4),
    "cell": ParagraphStyle("cell", fontName="Pop", fontSize=8.4, leading=11.2, textColor=DARK),
    "cellb": ParagraphStyle("cellb", fontName="PopM", fontSize=8.4, leading=11.2, textColor=DARK),
}
def P(t, s="p"): return Paragraph(t, st[s])
def bullets(items, s="p"): return [P("&bull;&nbsp;&nbsp;" + i, s) for i in items]
def table(rows, widths, header=True):
    data = [[P(c, "cellb" if (header and r == 0) else "cell") for c in row] for r, row in enumerate(rows)]
    t = Table(data, colWidths=widths, repeatRows=1 if header else 0)
    style = [("VALIGN", (0, 0), (-1, -1), "TOP"), ("LINEBELOW", (0, 0), (-1, -1), 0.3, colors.HexColor("#EBD5CB")),
             ("TOPPADDING", (0, 0), (-1, -1), 3), ("BOTTOMPADDING", (0, 0), (-1, -1), 3)]
    if header: style += [("BACKGROUND", (0, 0), (-1, 0), LIGHT), ("LINEBELOW", (0, 0), (-1, 0), 0.8, ACC)]
    t.setStyle(TableStyle(style)); return t

# ---------- donnees (identiques au code livre : PatinaEngine.h, PluginProcessor.cpp) ----------
PRESETS = [("Patina Classic", "Démarrage", "Un peu de tout : vinyle discret, léger pleurage, saturation TUBEPAIR, petit espace, usure légère. Preset de départ."),
           ("Dusty Vinyl", "Mix complet", "Disque poussiéreux : craquements qui suivent la musique, pleurage lent, aigus et graves bornés."),
           ("Worn Cassette", "Mix complet", "Cassette fatiguée : souffle, pleurage et scintillement, saturation TRANSFORMER, décrochages."),
           ("VHS Memories", "Claviers", "Magnétoscope : souffle VHS, chorus stéréo du pleurage, un peu de numérique et d'espace."),
           ("Lo-Fi Beats Drums", "Batterie", "Le son lo-fi hip-hop : vinyle qui s'efface sur les frappes (DUCK), saturation, bits réduits."),
           ("Crunchy Drums", "Batterie", "Batterie écrasée : SHAPER au-dessus de 180 Hz et réduction de bits en parallèle."),
           ("Warm Keys", "Claviers", "Clavier chaleureux : bande 15, pleurage doux, TUBE, petite pièce."),
           ("Seasick Keys", "Claviers", "Pleurage profond et lent, FLUX élevé : le clavier ondule comme une bande déformée."),
           ("Guitar Chorus", "Guitare", "WOBBLE stéréo mélangé à 50 % : un chorus ample, sans autre couleur."),
           ("Spring Guitar", "Guitare", "Saturation douce et réverbération resserrée (300 Hz - 4,5 kHz) façon ressort."),
           ("Bass Grit", "Basse", "Grain sur la basse : TRANSFORMER au-dessus de 120 Hz, mélangé à 60 %, un peu de numérique."),
           ("Full Mix Glue", "Mix complet", "Vernis discret pour un mix : souffle de bande, saturation légère."),
           ("Old Radio", "Post-production", "Poste radio : bande 350 Hz - 3,5 kHz à pentes raides, TONE en MID, SPEAKER, mono."),
           ("8-Bit Dream", "Claviers", "Console 8 bits : bruit 8-BIT et réduction de fréquence et de bits, avec espace."),
           ("Broken Speaker", "Post-production", "Haut-parleur déchiré : SPEAKER dans le médium, décrochages."),
           ("Tape Dropouts", "Post-production", "Bande abîmée : MAGNETIC fort, décrochages fréquents et indépendants à gauche et à droite."),
           ("Hum & Hiss", "Post-production", "Ronflement secteur 50 Hz bien présent, le reste presque neutre."),
           ("Dreamy Space", "Guitare", "Chorus stéréo et longue réverbération sombre (predelay 60 ms) : ambiance rêveuse."),
           ("Lunar Transmission", "Post-production", "Liaison radio lointaine : bruit LUNAR LINK et ses bips, bande étroite, SPEAKER, décrochages, mono."),
           ("Faulty Wiring", "Post-production", "Câblage défectueux : buzz ELECTRIC qui suit un peu le signal, SHAPER, petits décrochages.")]
NOISES = "VINYL 1, VINYL 2 (craquements et crépitements, plus denses sur le 2), TAPE 7.5, TAPE 15 (souffle de magnétophone), CASSETTE, " \
         "VHS MACHINE (souffle étroit, sifflement de balayage, bourdonnement), RADIO (bande de la voix, évanouissements, parasites), " \
         "HUM 50 HZ, HUM 60 HZ (secteur et harmoniques), STUDIO (ambiance de pièce), STOMPBOX (souffle de pédale fuzz), 8-BIT, WHITE, PINK, " \
         "ELECTRIC (buzz de redressement et grésillements de faux contact), LUNAR LINK (liaison radio lointaine qui respire, avec des bips d'alternat)"
DISTS = [("TUBE", "Lampe polarisée : asymétrique, ajoute surtout l'harmonique 2, la plus douce."),
         ("TUBEPAIR", "Paire de lampes en push-pull : symétrique, harmonique 3, compression ronde. Type par défaut."),
         ("TRANSFORMER", "Transformateur : le grave sature en premier, coude progressif, très « gras »."),
         ("SPEAKER", "Haut-parleur en fin de course : asymétrique, crachotements sur les crêtes."),
         ("SHAPER", "Courbe cubique puis écrêtage net : mordant, précis."),
         ("FOLDBACK", "Repliement sinusoïdal : fuzz synthétique, harmoniques élevées.")]

W = A4[0] - 36 * mm
f = [NextPageTemplate("p"), Spacer(1, 1), PageBreak()]

f += [P("1. Présentation", "h1"),
      P("<b>PATINA</b> est un VST3 NINE HANDS | DSP qui ajoute de la vie et de la texture à n'importe quel enregistrement, dans l'esprit de "
        "<b> </b> : la chaleur des appareils d'autrefois (disques vinyles, magnétophones, cassettes, magnétoscopes, "
        "premiers échantillonneurs), qui fonctionne aussi bien sur une production moderne."),
      P("Six modules, de gauche à droite dans l'ordre du signal : <b>NOISE</b> (bruits), <b>WOBBLE</b> (pleurage et scintillement), <b>DISTORT</b> "
        "(saturation), <b>DIGITAL</b> (réduction de fréquence d'échantillonnage et de bits), <b>SPACE</b> (réverbération) et <b>MAGNETIC</b> "
        "(usure, variations de niveau et décrochages de la bande). Chacun a son moteur <b>FLUX</b>, qui ajoute des fluctuations aléatoires propres "
        "au module, et un gros potard qui en dose la quantité. Le curseur <b>MAGNITUDE</b> règle d'un seul geste l'intensité de tout le traitement."),
      P("2. Installation", "h1")]
f += bullets(["<b>Windows</b> : téléchargez <b>Patina-VST3-Windows.zip</b> (bouton du dépôt GitHub Nine-Hands-Dsp/Patina ou application Backline), "
              "décompressez-le et copiez <b>Patina.vst3</b> dans <b>C:\\Program Files\\Common Files\\VST3\\</b>.",
              "<b>macOS</b> (universel, Apple Silicon et Intel) : téléchargez <b>Patina-VST3-macOS.zip</b>, copiez <b>Patina.vst3</b> dans "
              "<b>~/Library/Audio/Plug-Ins/VST3/</b>, puis lancez une fois dans le Terminal : "
              "<i>xattr -cr ~/Library/Audio/Plug-Ins/VST3/Patina.vst3</i> (retire la quarantaine du téléchargement).",
              "<b>Reaper</b> : Options &gt; Préférences &gt; Plug-ins &gt; VST &gt; <i>Re-scan</i>. Le plugin apparaît sous le nom "
              "<b>Patina (NINE HANDS | DSP)</b>. Pour le piloter en MIDI, la piste doit recevoir le MIDI du contrôleur."])

ov = [["N°", "Élément", "Rôle"],
      ["1", "MAGNITUDE", "Intensité de tout le traitement : les six gros potards, INPUT, OUTPUT et l'EQ en même temps (section 4)."],
      ["2", "Barre de presets", "Flèches = preset précédent / suivant, clic sur le nom = menu des presets, SAVE = enregistrer un preset utilisateur. "
       "Devient la ligne d'état pendant un réglage."],
      ["3", "Bouton menu", "Même menu que le clic droit sur la façade : presets, MIDI, taille de la fenêtre, Glow."],
      ["4", "Afficheurs", "Une animation par module : forme d'onde du bruit, courbe du pleurage, lampes qui rougeoient, onde en escalier du numérique, "
       "cercles qui respirent avec la réverbération, pistes gauche / droite de la bande."],
      ["5 à 10", "Modules", "NOISE, WOBBLE, DISTORT, DIGITAL, SPACE, MAGNETIC : réglages propres à chaque module (section 5)."],
      ["11", "FLUX", "Un curseur par module : quantité de fluctuations aléatoires (section 4)."],
      ["12", "Voyants + gros potards", "Le voyant allume / éteint le module ; le gros potard en dose la quantité."],
      ["13", "IN", "GAIN d'entrée : attaque plus ou moins fort DISTORT et DIGITAL."],
      ["14", "EQ", "Interrupteur, CUT (coupe-bas et coupe-haut, pentes au choix) et TONE (TILT ou MID)."],
      ["15", "OUT", "WIDTH (image stéréo) et GAIN de sortie."]]
f += [PageBreak(), P("3. Vue d'ensemble de l'interface", "h1"), img(annotated, W), Spacer(1, 3 * mm),
      table(ov, [12 * mm, 32 * mm, W - 44 * mm]), PageBreak()]

f += [P("4. Commandes communes", "h1"), P("Gros potards et voyants", "h2"),
      P("Chaque module a son gros potard sur le bandeau crème : c'est la <b>quantité</b> du module (à zéro, il est entièrement transparent). "
        "Son anneau lumineux montre la valeur. Le <b>voyant</b> au-dessus allume ou éteint le module, en fondu sans craquement ; éteint, la carte du module "
        "est voilée de hachures, et un clic sur ce voile le rallume. Tourner le gros potard d'un module éteint ne le rallume pas : utilisez le voyant."),
      P("MAGNITUDE", "h2"),
      P("Le curseur MAGNITUDE (de 0 à 100 %, 100 % par défaut) multiplie les six gros potards, l'<b>INPUT</b>, l'<b>OUTPUT</b> et l'<b>EQ</b> : "
        "à 0 %, Patina est neutre ; à 100 %, chaque module donne ce que règle son gros potard. Il reste accessible même quand on parcourt les presets : "
        "réglez d'abord le caractère, puis dosez-le avec MAGNITUDE. Automatisé, il fait des intros, des ponts et des transitions spectaculaires."),
      P("FLUX", "h2"),
      P("Chaque module a son curseur FLUX (en bas de la carte) : des fluctuations lentes et aléatoires, propres au module, qui imitent l'instabilité des "
        "appareils analogiques. Un peu de FLUX donne de la vie et de la texture ; beaucoup donne des résultats plus marqués. NOISE : niveau qui respire ; "
        "WOBBLE : vitesses et profondeur qui dérivent ; DISTORT : saturation qui varie ; DIGITAL : horloge instable ; SPACE : durée et modulation de la "
        "réverbération ; MAGNETIC : vitesse des variations et fréquence des décrochages."),
      KeepTogether([img(off_img, W * 0.62), P("Module DIGITAL éteint : la carte est voilée, un clic dessus le rallume.", "small")])]

f += [PageBreak(), P("5. Les modules", "h1"),
      KeepTogether([img(disp_img, W), P("Les afficheurs (preset VHS Memories).", "small")]),
      P("NOISE : les bruits", "h2"),
      P("Ajoute un bruit sans toucher au signal. <b>TYPE</b> (flèches, clic sur le nom pour la liste, ou molette) : " + NOISES + ". "
        "Chaque type est calibré à son niveau : à fond, un souffle sort vers −17 dBFS RMS, un vinyle vers −24 dBFS."),
      table([["Commande", "Effet"],
             ["Gros potard", "Niveau du bruit."],
             ["TONE", "Inclinaison du bruit : à droite plus d'aigus et moins de grave, à gauche l'inverse (±10 dB)."],
             ["ROUTING", "PRE (défaut) : le bruit entre en tête de chaîne et passe par tous les modules. POST : il est ajouté après l'EQ, propre."],
             ["FOLLOW", "Le bruit suit le niveau joué : à 100 %, il n'apparaît que quand la musique joue."],
             ["DUCK", "Le bruit s'efface sur les crêtes, avec une attaque lente : effet de compresseur qui pompe."]], [28 * mm, W - 28 * mm]),
      P("WOBBLE : pleurage et scintillement", "h2"),
      P("Les variations de hauteur des appareils instables (platine, magnétophone) : une ligne à retard modulée, dont le chemin direct est aligné."),
      table([["Commande", "Effet"],
             ["Gros potard", "Profondeur : jusqu'à environ 55 centièmes de demi-ton pour le wow, 14 pour le flutter."],
             ["WOW / FLUTTER", "Équilibre entre le pleurage lent (à gauche) et le scintillement rapide (à droite) ; au milieu, les deux à fond."],
             ["RATE (gauche)", "Vitesse du wow, 0,1 à 8 Hz (1 Hz par défaut)."],
             ["RATE (droite)", "Vitesse du flutter, 2 à 30 Hz (10 Hz par défaut)."],
             ["STEREO", "Variations décalées entre gauche et droite : WOBBLE devient un chorus stéréo."],
             ["MIX", "Mélange avec le son direct. Vers 50 % avec STEREO : un chorus ample."]], [28 * mm, W - 28 * mm]),
      P("DISTORT : saturation et distorsion", "h2"),
      table([["Type", "Caractère"]] + [list(d) for d in DISTS], [28 * mm, W - 28 * mm]),
      P("<b>Gros potard</b> : quantité de distorsion (jusqu'à +34 dB d'attaque). Le volume est <b>compensé automatiquement</b> : on monte la saturation "
        "sans que le niveau s'emballe (à fond, environ +2 dB, comme une vraie saturation plus dense), et les crêtes du signal saturé sont plafonnées. "
        "<b>FOCUS</b> : les deux flèches du curseur vertical bornent la bande de fréquences distordue (glisser une flèche, ou la bande entière) ; "
        "le reste passe intact. <b>MIX</b> : mélange avec le son direct. Traitement suréchantillonné 4x pour limiter le repliement."),
      P("DIGITAL : réduction numérique", "h2"),
      table([["Commande", "Effet"],
             ["Gros potard", "Quantité de réduction : fréquence d'échantillonnage jusqu'à environ 1/150 de celle du projet, résolution jusqu'à 3 bits."],
             ["RATE / BITS", "Équilibre entre la réduction de fréquence (à gauche) et de résolution (à droite) ; au milieu, les deux."],
             ["FOCUS + CUT", "Bande de fréquences réduite. CUT allumé : seule cette bande sort (le reste est coupé)."],
             ["SMOOTH", "Adoucit l'arête numérique (filtre qui suit la fréquence réduite)."],
             ["MIX", "Mélange avec le son direct."]], [28 * mm, W - 28 * mm]),
      P("SPACE : réverbération", "h2"),
      table([["Commande", "Effet"],
             ["Gros potard", "Balance son direct / réverbéré, à puissance constante (à fond : uniquement la réverbération)."],
             ["DECAY", "Durée, de 0,25 s à 12 s. Le niveau de la réverbération est compensé selon la durée."],
             ["FOCUS", "Bande de fréquences envoyée à la réverbération (120 Hz - 9 kHz par défaut), qui règle aussi l'amortissement des aigus."],
             ["PREDELAY", "Retard avant la réverbération, 0 à 250 ms : sépare le son direct de son espace."],
             ["STEREO", "Allumé : réverbération large ; éteint : réverbération mono au centre."]], [28 * mm, W - 28 * mm]),
      P("MAGNETIC : la bande qui s'use", "h2"),
      table([["Commande", "Effet"],
             ["Gros potard", "Quantité : usure jusqu'à −9 dB, variations rapides jusqu'à −4 dB (la perte moyenne est en partie rattrapée)."],
             ["WEAR / FLUTTER", "Équilibre entre l'usure lente (à gauche) et les variations rapides de niveau (à droite)."],
             ["STEREO", "Allumé : usure et décrochages indépendants à gauche et à droite ; éteint : identiques sur les deux canaux."],
             ["RATE", "Vitesse des variations rapides, 2,5 à 24,5 Hz."],
             ["DROPOUTS", "Décrochages : chutes soudaines de 10 à 36 dB, avec perte d'aigus, de 30 à 210 ms, jusqu'à 3,5 par seconde."]], [28 * mm, W - 28 * mm])]

f += [PageBreak(), P("6. IN, EQ et OUT", "h1")]
f += [table([["Commande", "Plage", "Effet"],
             ["IN : GAIN", "−18 à +18 dB", "Niveau d'entrée : plus fort, DISTORT et DIGITAL sont attaqués plus fort (le bruit en PRE aussi)."],
             ["EQ (voyant)", "On / Off", "Active l'EQ, en fondu."],
             ["CUT", "20 Hz à 20 kHz", "Flèche du bas : coupe-bas ; flèche du haut : coupe-haut ; glisser la bande entière les déplace ensemble."],
             ["MODE (CUT)", "Soft / Hard", "Pente de chaque coupure : douce (12 dB par octave) ou raide (24 dB par octave)."],
             ["TONE", "−100 à +100", "TILT : à droite plus d'aigus et moins de grave (±9 dB). MID : bosse (à droite) ou creux (à gauche) dans le médium."],
             ["MODE (TONE)", "Tilt / Mid", "Choisit le comportement de TONE."],
             ["OUT : WIDTH", "0 à 200 %", "0 % = mono, 100 % = image d'origine, 200 % = élargie."],
             ["OUT : GAIN", "−18 à +18 dB", "Niveau de sortie : pratique pour comparer avec et sans Patina à volume égal."]], [26 * mm, 26 * mm, W - 52 * mm]),
      P("MAGNITUDE agit aussi sur IN, OUT et l'EQ : à 0 %, gains à 0 dB, CUT grand ouvert, TONE neutre. Un garde-fou transparent empêche la sortie "
        "de dépasser 0 dBFS (il n'agit qu'au-dessus de −0,2 dBFS).", "small")]
f += [P("Souris", "h2")]
f += bullets(["<b>Potards</b> : glisser vers le haut pour augmenter (<b>Maj</b> = réglage fin), molette, <b>double-clic</b> = valeur par défaut. "
              "Marqueur, chapeau et ombre tournent ensemble.",
              "<b>Curseurs</b> (WOW / FLUTTER, DECAY, FLUX, FOCUS, CUT, MAGNITUDE) : cliquer ou glisser, molette, double-clic = valeur par défaut. "
              "Sur FOCUS et CUT, glisser entre les deux flèches déplace toute la bande.",
              "<b>Boutons</b> (ROUTING, STEREO, CUT, MODE, EQ, voyants) : un clic bascule.",
              "<b>Clic droit sur un réglage</b> : <b>Set Value</b> pour taper une valeur au clavier (par exemple 2,5 kHz, -6 dB, 120 ms, 35 %) et "
              "<b>Reset To Default</b>.",
              "<b>Undo</b> / <b>Redo</b> (clic droit ou menu des presets) : annule ou rétablit les derniers réglages faits à la souris et les changements "
              "de preset, jusqu'à 200 pas. L'automation du DAW et le MIDI ne sont pas concernés."])

midi = [["Commande", "Type"],
        ["Potards, curseurs, FOCUS, CUT, MAGNITUDE", "Continu : toute la course. Patina apprend la course réellement envoyée par la pédale d'expression "
         "(0 et 100 % exacts même si elle n'envoie que 2-116), avec de petites zones mortes aux butées."],
        ["TYPE de NOISE et de DISTORT", "0-127 réparti sur les types."],
        ["Voyants, ROUTING, STEREO, CUT, MODE, EQ", "À accrochage (défaut) : 64-127 = allumé, 0-63 = éteint. Momentané : chaque appui bascule."],
        ["Program Change", "Non apprenable : le programme n charge le preset usine n+1 (programme 0 = Patina Classic)."]]
f += [P("7. MIDI", "h1"),
      P("Les 58 réglages se pilotent par un footswitch, une pédale d'expression ou un contrôleur MIDI. <b>Aucun CC n'est assigné par défaut</b> : "
        "tout passe par le <b>MIDI Learn</b>.")]
f += bullets(["<b>Clic droit sur une commande</b> (potard, curseur, bouton, voyant, sélecteur) : <b>MIDI Learn</b>, <b>Clear MIDI</b>, "
              "<b>Cancel MIDI learn</b>. La ligne d'état affiche <b>MIDI LEARN</b> tant qu'elle attend ; le premier CC reçu est assigné et confirmé. "
              "Un CC déjà utilisé par une autre commande lui est retiré.",
              "<b>Clic droit ailleurs &gt; MIDI</b> : Learn de chaque réglage, rangés par groupe (Main, Flux, Noise, Wobble, Distort, Digital, Space, "
              "Magnetic, Master), <b>Clear all MIDI assignments</b>, boutons MIDI à accrochage ou momentanés.",
              "Les assignations (et la course apprise de chaque pédale) sont enregistrées avec le projet ; tous les réglages sont aussi automatisables depuis le DAW."])
f += [KeepTogether([Spacer(1, 1 * mm), table(midi, [62 * mm, W - 62 * mm])])]

f += [P("8. Fenêtre, menus et ligne d'état", "h1")]
f += bullets(["La fenêtre s'ouvre à la taille par défaut, <b>60 %</b> tant que vous n'en choisissez pas une autre, et ne peut jamais être plus petite.",
              "Clic droit (ou bouton menu, les trois traits en haut à droite) &gt; <b>Plugin size</b> : <b>60 %</b>, <b>75 %</b> ou <b>100 %</b> ; <b>Default size</b> choisit la taille d'ouverture de toutes "
              "les nouvelles fenêtres de Patina. On peut aussi agrandir la fenêtre par son coin, jusqu'à 150 % (proportions conservées).",
              "Clic droit &gt; <b>Glow intensity</b> : <b>25 %</b>, <b>50 %</b>, <b>75 %</b> ou <b>100 %</b> (par défaut) dose le halo des anneaux, des voyants, "
              "des afficheurs et de MAGNITUDE. Commun à toutes les instances.",
              "Les menus du clic droit s'ouvrent là où vous cliquez.",
              "Le bouton de contournement de REAPER (bypass de l'effet) passe par le réglage <b>Bypass</b> de Patina : fondu sans clic, et le son "
              "contourné reste aligné avec les autres pistes (même latence).",
              "La <b>barre de presets</b> et la <b>ligne d'état</b> partagent la pastille du haut : au repos, le preset en cours, suivi de <b>*</b> quand un "
              "réglage a changé depuis son chargement ; dès qu'un "
              "réglage bouge (souris, automation, MIDI), la valeur s'affiche en direct puis s'efface ; un clic fait revenir la barre de presets."])
f += [KeepTogether([img(bar_img, 90 * mm), P("La pastille : barre de presets, puis ligne d'état pendant un réglage.", "small")]),
      KeepTogether([img(glow_img, W * 0.5), P("Glow 25 %, 50 % et 100 %.", "small")])]

pre = [["PC", "Preset", "Catégorie", "Caractère"]] + [[str(i), "<b>" + n + "</b>", c, d] for i, (n, c, d) in enumerate(PRESETS)]
f += [PageBreak(), P("9. Presets", "h1"),
      P("Les 20 presets usine sont des programmes VST3 : menu des presets du DAW, nom de la barre de presets (clic = menu rangé par catégorie), "
        "clic droit &gt; Factory Presets. Les <b>flèches</b> parcourent les presets usine puis vos presets."),
      table(pre, [9 * mm, 35 * mm, 31 * mm, W - 75 * mm]),
      P("Vos presets", "h2"),
      *bullets(["<b>SAVE</b> enregistre vos réglages sous le nom de votre choix : les <b>presets utilisateur</b> sont en nombre illimité, rangés par nom, "
                "communs à toutes les instances (%APPDATA%\\Nine Hands DSP\\Patina\\ sous Windows, ~/Library/Nine Hands DSP/Patina/ sous macOS).",
                "Sur un preset utilisateur, SAVE propose <b>Save</b> (le remplacer) ou <b>Save As New Preset</b> ; <b>Delete</b> le supprime (avec confirmation).",
                "<b>Set As Startup Preset</b> : les réglages actuels deviennent ceux de chaque nouvelle instance de Patina ; <b>Reset Startup Preset</b> "
                "revient à Patina Classic."]),
      Spacer(1, 3 * mm), KeepTogether([img(vhs_img, W * 0.8), P("Le preset VHS Memories.", "small")])]

f += [P("10. Conseils d'utilisation", "h1")]
f += bullets(["<b>Commencez par un preset</b> proche de ce que vous cherchez, puis dosez avec <b>MAGNITUDE</b> : c'est le moyen le plus rapide de trouver la bonne quantité.",
              "<b>Batterie</b> : DISTORT avec FOCUS au-dessus de 150 Hz pour garder le pied intact, DIGITAL en MIX 50 à 70 %, NOISE avec DUCK pour que le vinyle "
              "se range sous les frappes.",
              "<b>Claviers et guitares</b> : WOBBLE en STEREO avec MIX vers 50 % pour un chorus, ou à 100 % avec peu de FLUTTER pour un pleurage de bande. "
              "Dans la chaîne Reaper, Patina se place après Ampire et Impulse (son d'ampli enregistré) ; avant eux, il colore comme une pédale. Avec une "
              "7 cordes accordée en Sol ou plus bas, gardez le coupe-bas de CUT et le FOCUS de DISTORT bas pour ne pas amincir les cordes graves.",
              "<b>Mix complet</b> : petites quantités partout et FLUX modéré ; NOISE en POST pour un bruit qui ne sature pas.",
              "<b>Transitions</b> : automatisez MAGNITUDE de 0 à 100 % pour faire « vieillir » une partie, ou CUT pour un effet de radio.",
              "<b>Latence</b> : environ 15 ms (pleurage + suréchantillonnage), annoncée au DAW et compensée automatiquement par Reaper."], "tip")

tech = [["Format", "VST3 - Windows 64 bits, macOS universel (Apple Silicon + Intel) - NINE HANDS | DSP"],
        ["Canaux", "mono vers stéréo, stéréo vers stéréo"],
        ["NOISE", "16 bruits générés et calibrés, inclinaison, suivi du niveau, effacement sur les crêtes, routage pré / post"],
        ["WOBBLE", "ligne à retard interpolée (Hermite), retard central de 14 ms, chemin direct aligné"],
        ["DISTORT", "6 courbes, suréchantillonnage 4x (filtres demi-bande de 47 points), bande FOCUS, compensation de volume et plafond des crêtes"],
        ["DIGITAL", "échantillonneur-bloqueur, quantification à résolution continue, filtre SMOOTH qui suit la fréquence réduite"],
        ["SPACE", "réverbération FDN à 8 lignes (matrice de Householder), diffusion à 4 passe-tout, modulation, amortissement des aigus"],
        ["MAGNETIC", "modulations de niveau lente et rapide, décrochages aléatoires avec perte d'aigus"],
        ["EQ", "coupe-bas et coupe-haut 12 / 24 dB par octave, TILT ou MID ±9 dB, largeur stéréo M/S"],
        ["Latence", "environ 15 ms (707 échantillons à 48 kHz), annoncée à l'hôte"],
        ["Fréquences", "44,1 - 192 kHz"],
        ["Presets", "20 usine (programmes VST3) + utilisateur en nombre illimité, preset de démarrage, Undo / Redo (200 pas)"],
        ["Bypass", "paramètre de contournement reconnu par l'hôte, fondu de 20 ms, latence conservée"],
        ["MIDI", "MIDI Learn sur les 58 réglages, aucun CC assigné par défaut, boutons à accrochage ou momentanés, Program Change"],
        ["Fenêtre", "60 % (960 x 650) / 75 % / 100 %, jamais moins de 60 %, jusqu'à 150 % par le coin ; Glow 25 - 100 %"],
        ["Stabilité", "réglages lissés, interrupteurs en fondu, garde-fou de sortie ; anti-gel v2 (le thread audio n'appelle jamais l'hôte)"]]
f += [KeepTogether([P("11. Caractéristiques techniques", "h1"), table(tech, [26 * mm, W - 26 * mm], header=False)])]

def deco(c, doc):
    c.saveState()
    c.setFillColor(DARK); c.rect(0, A4[1] - 6 * mm, A4[0], 6 * mm, stroke=0, fill=1)
    c.setFillColor(ACC); c.rect(0, A4[1] - 6.8 * mm, A4[0], 0.8 * mm, stroke=0, fill=1)
    c.setFont("Pop", 7.5); c.setFillColor(GREY)
    c.drawString(18 * mm, 10 * mm, "Patina (NINE HANDS | DSP) · v" + VERSION)
    c.drawRightString(A4[0] - 18 * mm, 10 * mm, str(doc.page))
    c.restoreState()

doc = BaseDocTemplate(OUT, pagesize=A4, leftMargin=18 * mm, rightMargin=18 * mm, topMargin=16 * mm, bottomMargin=18 * mm,
                      title="PATINA - Notice v" + VERSION, author="NINE HANDS | DSP")
# ---- Couverture « minimale » : gabarit fixe commun a toutes les notices (mm depuis le HAUT, logo et bandeau depuis le bas) ----
COVER_NAME, COVER_SUB, COVER_LANG = "PATINA", "Couleur vintage", "FRANÇAIS"
PEDAL_H, PEDAL_MAXW, PEDAL_TOP = 82 * mm, 115 * mm, 84 * mm
LANG_TOP = 18 * mm
NAME_TOP, NAME_PT = 194 * mm, 30
SUB_TOP, SUB_PT = 208 * mm, 10
LOGO_W, LOGO_BOTTOM = 38 * mm, 22 * mm
BAND_H = 3 * mm
def cover_bg(c, doc):
    c.saveState(); c.setFillColor(colors.black); c.rect(0, 0, A4[0], A4[1], stroke=0, fill=1)
    c.setFillColor(ACC); c.rect(0, 0, A4[0], BAND_H, stroke=0, fill=1)
    def line(text, top, font, size, cs, col):
        w = pdfmetrics.stringWidth(text, font, size) + cs * (len(text) - 1)
        t = c.beginText((A4[0] - w) / 2, A4[1] - top - size * 0.8); t.setFont(font, size); t.setCharSpace(cs)
        t.setFillColor(col); t.textOut(text); c.drawText(t)
    line(COVER_LANG, LANG_TOP, "PopM", 8.5, 0, ACC_L)
    ci = Image.open(cover); iw, ih = ci.size
    cw = iw / 1.32; pad = int(cw * 0.16); ch = (ih - pad) / 1.2
    k = min(PEDAL_H / ch, PEDAL_MAXW / cw)
    dw, dh = iw * k, ih * k
    y0 = A4[1] - (PEDAL_TOP + (PEDAL_H - ch * k) / 2) + pad * k
    c.drawImage(cover, (A4[0] - dw) / 2, y0 - dh, dw, dh)
    line(COVER_NAME, NAME_TOP - NAME_PT * 0.02, "Title", NAME_PT, NAME_PT * 0.5, colors.white)
    line(COVER_SUB, SUB_TOP, "Pop", SUB_PT, 1.5, colors.HexColor("#BDC4B8"))
    lw, lh = Image.open(LOGO_PNG).convert("RGBA").getchannel("A").getbbox()[2:]
    lg = Image.open(LOGO_PNG).convert("RGBA"); lg = lg.crop(lg.getchannel("A").getbbox())
    lp = os.path.join(TMP, "_logo_crop.png"); lg.save(lp)
    c.drawImage(lp, (A4[0] - LOGO_W) / 2, LOGO_BOTTOM, LOGO_W, LOGO_W * lg.height / lg.width, mask="auto")
    c.restoreState()
doc.addPageTemplates([PageTemplate(id="cover", frames=[Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="fc")], onPage=cover_bg),
                      PageTemplate(id="p", frames=[Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")], onPage=deco)])
doc.build(f)
print(OUT)
