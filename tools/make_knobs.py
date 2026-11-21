#!/usr/bin/env python3
"""Calques des potards de Patina pour nh::Knob (lumiere en haut a gauche a 45 deg)."""
import pathlib
from knobs import knob_layer_set
ROOT = pathlib.Path(__file__).resolve().parent.parent
for name, kind, px in (("knob_small", "plain", 512), ("knob_big", "bar", 640)):
    L, kpx, pad = knob_layer_set(kind, px)
    for k, im in L.items():
        im.save(ROOT / f"{name}_{k}.png", optimize=True)
    print(name, "potard", kpx, "px dans un cadre de", px, "(marge", pad, ")")
