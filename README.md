# Patina — NINE HANDS | DSP

**Patina** est un VST3 de couleur vintage pour Windows et macOS, dans l'esprit de RC-20 Retro Color : six modules d'effets d'appareils anciens (bruit, pleurage, distorsion, numérique, espace, bande magnétique), chacun animé par un moteur de fluctuations aléatoires (**FLUX**), et un curseur **MAGNITUDE** qui dose tout le traitement d'un seul geste.

<p align="center">
  <a href="https://github.com/Nine-Hands-Dsp/Patina/releases/latest/download/Patina-VST3-Windows.zip"><img alt="Télécharger pour Windows" src="https://img.shields.io/badge/%E2%AC%87%20T%C3%A9l%C3%A9charger-Windows-0078D6?style=for-the-badge"></a>
  <a href="https://github.com/Nine-Hands-Dsp/Patina/releases/latest/download/Patina-VST3-macOS.zip"><img alt="Télécharger pour macOS" src="https://img.shields.io/badge/%E2%AC%87%20T%C3%A9l%C3%A9charger-macOS-111111?style=for-the-badge&logo=apple&logoColor=white"></a>
  <br>
  <a href="https://github.com/Nine-Hands-Dsp/Patina/releases/latest/download/Patina-Notice.pdf"><img alt="Télécharger la notice (PDF)" src="https://img.shields.io/badge/%F0%9F%93%96%20Notice-PDF-919496?style=for-the-badge"></a>
  <br>
  <a href="https://github.com/Nine-Hands-Dsp/Patina/releases/latest"><img alt="Dernière version" src="https://img.shields.io/github/v/release/Nine-Hands-Dsp/Patina?label=derni%C3%A8re%20version&color=f8502a"></a>
</p>

## Installation

Les boutons ci-dessus téléchargent toujours la dernière version.

- **Windows** : décompresser et copier `Patina.vst3` dans `C:\Program Files\Common Files\VST3`.
- **macOS** : copier `Patina.vst3` dans `~/Library/Audio/Plug-Ins/VST3`, puis lancer une fois `xattr -cr ~/Library/Audio/Plug-Ins/VST3/Patina.vst3` dans le Terminal.
- Dans Reaper : *Options > Preferences > Plug-ins > VST > Re-scan*. Le plugin apparaît sous **Patina (NINE HANDS | DSP)**.

## Commandes

Le signal traverse les modules de gauche à droite. Chaque **gros potard** dose son module (à zéro, le module est transparent) ; le voyant au-dessus l'allume ou l'éteint (éteint, la carte est voilée : un clic dessus la rallume). Chaque module a son curseur **FLUX** (fluctuations aléatoires propres au module).

| Module | Commandes |
|---|---|
| **NOISE** | TYPE (vinyle, bande 7,5 / 15, cassette, VHS, radio, ronflement 50 / 60 Hz, studio, pédale, 8 bits, blanc, rose), TONE (inclinaison), ROUTING (PRE : en tête de chaîne ; POST : après l'EQ), FOLLOW (le bruit suit le niveau joué), DUCK (le bruit s'efface sur les attaques). Gros potard : niveau du bruit. |
| **WOBBLE** | WOW ⇌ FLUTTER (équilibre pleurage lent / scintillement rapide), RATE du wow, RATE du flutter, STEREO (variations décalées entre gauche et droite : chorus), MIX. Gros potard : profondeur. |
| **DISTORT** | TYPE (TUBE, TUBEPAIR, TRANSFORMER, SPEAKER, SHAPER, FOLDBACK), FOCUS (bande de fréquences distordue), MIX. Gros potard : quantité de distorsion (volume compensé automatiquement). |
| **DIGITAL** | RATE ⇌ BITS (réduction de fréquence d'échantillonnage / de résolution), FOCUS + CUT (CUT : ne garde que la bande traitée), SMOOTH (adoucit l'arête numérique), MIX. Gros potard : quantité. |
| **SPACE** | DECAY (durée), FOCUS (bande réverbérée), PREDELAY, STEREO. Gros potard : balance sec / réverbéré. |
| **MAGNETIC** | WEAR ⇌ FLUTTER (usure lente / variations rapides du niveau), STEREO, RATE, DROPOUTS (décrochages). Gros potard : quantité. |
| **MAGNITUDE** | Dose en même temps les six gros potards, l'INPUT, l'OUTPUT et l'EQ : idéal à automatiser pour les intros et les transitions. |
| **IN / EQ / OUT** | GAIN d'entrée (attaque plus fort DISTORT et DIGITAL), EQ (CUT : coupe-bas et coupe-haut, pente douce ou raide ; TONE : TILT ou MID), WIDTH (0 = mono, 100 % = d'origine, 200 % = élargi), GAIN de sortie. |

Clic droit sur la façade (ou bouton ☰) : presets usine par catégorie et presets utilisateur, MIDI, taille de la fenêtre (60 / 75 / 100 %, jusqu'à 150 % au coin), intensité des halos (Glow). Clic droit sur une commande : son MIDI Learn. Aucun CC n'est assigné par défaut ; les Program Change chargent les presets usine.

## Moteur

Bruits générés (craquements de vinyle, souffles, ronflements, VHS…) calibrés type par type ; pleurage et scintillement par ligne à retard interpolée (Hermite) avec chemin sec aligné ; six courbes de saturation en suréchantillonnage 4x, bande FOCUS séparée, compensation de volume automatique et plafond des crêtes ; échantillonneur bloqueur et quantification à résolution continue ; réverbération FDN à 8 lignes avec diffusion, modulation et amortissement ; modulations de niveau, décrochages aléatoires avec perte d'aigus ; EQ à pentes 12 / 24 dB par octave. Tous les réglages sont lissés et les interrupteurs passent en fondu (aucun craquement) ; garde-fou en sortie au-dessus de −0,2 dBFS. Latence fixe d'environ 15 ms (707 échantillons à 48 kHz), annoncée à l'hôte. Anti-gel v2.

## Construction

```
cmake -B build && cmake --build build --config Release
```

JUCE 8.0.15 est téléchargé automatiquement. Le visuel est généré par `tools/make_art.py --static`, les calques des potards par `tools/make_knobs.py`, `Layout.h` par `tools/make_layout.py`, les captures de contrôle par `tools/render`. Test du moteur : `g++ -O2 -std=c++17 -I. dsp_test.cpp -o dsp_test && ./dsp_test`.
