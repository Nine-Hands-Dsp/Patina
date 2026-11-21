#!/usr/bin/env python3
"""Ecrit Layout.h (reperes du plugin, unites 960 x 650) a partir de tools/layout.json (make_art.py --static)."""
import json, pathlib
HERE = pathlib.Path(__file__).resolve().parent
L = json.loads((HERE / "layout.json").read_text())
def col(h): return "0xff" + h.lstrip("#")
o = ["#pragma once", "#include <juce_graphics/juce_graphics.h>", "",
     "// PATINA - reperes de l'interface (unites du plugin, fond 2880 x 1950 px = 960 x 650 unites).",
     "// Fichier genere par tools/make_layout.py a partir de tools/layout.json (tools/make_art.py --static).",
     "namespace layout", "{",
     f"    constexpr float frameW = {L['size']['w']}.0f, frameH = {L['size']['h']}.0f;",
     "    struct Knob { const char* id; float x, y, r; juce::uint32 acc; bool master; };",
     "    struct Button { const char* id; float x, y, r; juce::uint32 acc; bool text; };",
     "    struct Selector { const char* id; float x, y, w, h; juce::uint32 acc; };",
     "    struct HSlider { const char* id; float x0, x1, y0, y1; juce::uint32 acc; bool fill; };",
     "    struct VSlider { const char* id; float x, y0, y1; juce::uint32 acc; bool cut; float cutY; };",
     "    struct Flux { const char* id; float x0, x1, y; juce::uint32 acc; };",
     "    struct Card { float x, y, w, h; juce::uint32 acc; };",
     "    struct Big { const char* id; float x, y, ledX, ledY; juce::uint32 acc; };",
     "    struct Display { float x, y; juce::uint32 acc; };",
     "    struct Modes { const char* id; float x, y, w, h; const char* icon0; const char* icon1; };"]
def arr(name, typ, items, fmt):
    o.append(f"    const {typ} {name}[{len(items)}] {{")
    for it in items: o.append("        { " + fmt(it) + " },")
    o.append("    };")
arr("knobs", "Knob", L["knobs"], lambda k: f'"{k["id"]}", {k["x"]:.2f}f, {k["y"]:.2f}f, {k["r"]:.2f}f, {col(k["acc"])}, {"true" if k["kind"]=="master" else "false"}')
arr("buttons", "Button", L["buttons"], lambda k: f'"{k["id"]}", {k["x"]:.2f}f, {k["y"]:.2f}f, {k["r"]:.2f}f, {col(k["acc"])}, {"true" if k["kind"]=="text" else "false"}')
arr("selectors", "Selector", L["selectors"], lambda k: f'"{k["id"]}", {k["x"]:.2f}f, {k["y"]:.2f}f, {k["w"]:.2f}f, {k["h"]:.2f}f, {col(k["acc"])}')
arr("hsliders", "HSlider", L["hsliders"], lambda k: f'"{k["id"]}", {k["x0"]:.2f}f, {k["x1"]:.2f}f, {k["y0"]:.2f}f, {k["y1"]:.2f}f, {col(k["acc"])}, {"true" if k["fill"] else "false"}')
arr("vsliders", "VSlider", L["vsliders"], lambda k: f'"{k["id"]}", {k["x"]:.2f}f, {k["y0"]:.2f}f, {k["y1"]:.2f}f, {col(k["acc"])}, {"true" if k["cut"] else "false"}, {k["cy"]:.2f}f')
arr("flux", "Flux", L["flux"], lambda k: f'"{k["id"]}", {k["x0"]:.2f}f, {k["x1"]:.2f}f, {k["y"]:.2f}f, {col(k["acc"])}')
arr("cards", "Card", L["cards"], lambda k: f'{k["x"]:.2f}f, {k["y"]:.2f}f, {k["w"]:.2f}f, {k["h"]:.2f}f, {col(k["acc"])}')
arr("big", "Big", L["big"], lambda k: f'"{k["id"]}", {k["x"]:.2f}f, {k["y"]:.2f}f, {k["led"][0]:.2f}f, {k["led"][1]:.2f}f, {col(k["acc"])}')
arr("displays", "Display", L["displays"], lambda k: f'{k["x"]:.2f}f, {k["y"]:.2f}f, {col(k["acc"])}')
arr("modes", "Modes", L["modes"], lambda k: f'"{k["id"]}", {k["x"]:.2f}f, {k["y"]:.2f}f, {k["w"]:.2f}f, {k["h"]:.2f}f, "{k["paths"][0]}", "{k["paths"][1]}"')
e, c, m, p, mn = L["eqLed"], L["cut"], L["magnitude"], L["pill"], L["menu"]
o += [f"    const juce::Rectangle<float> eqLed {{ {e['x']}.0f, {e['y']}.0f, {e['w']}.0f, {e['h']}.0f }};",
      f"    constexpr float cutX0 = {c['x0']:.2f}f, cutX1 = {c['x1']:.2f}f, cutY = {c['y']:.2f}f;",
      f"    constexpr float magX0 = {m['x0']:.2f}f, magX1 = {m['x1']:.2f}f, magY = {m['y']:.2f}f;",
      f"    const juce::Rectangle<float> pill {{ {p['x']}.0f, {p['y']}.0f, {p['w']}.0f, {p['h']}.0f }};",
      f"    const juce::Rectangle<float> menuBtn {{ {mn['x']}.0f, {mn['y']}.0f, {mn['w']}.0f, {mn['h']}.0f }};",
      "    constexpr float bigKnobD = 76.0f, bigArcR = 40.5f;",
      "}"]
(HERE.parent / "Layout.h").write_text("\n".join(o) + "\n")
print("Layout.h ecrit")
