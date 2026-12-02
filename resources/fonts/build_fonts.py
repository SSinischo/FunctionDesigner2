import sys, os
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer
from fontTools import subset

src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
NEED = "−πτθ×÷→•≈°±√…≤≥≠›∑∫∂φλ∞²·"
UNI = list(range(0x20, 0x7f)) + list(range(0xa0, 0x180)) + list(range(0x370, 0x400)) + \
      list(range(0x2010, 0x2070)) + list(range(0x2190, 0x2200)) + list(range(0x2200, 0x2300)) + \
      [0x25cf, 0x25cb, 0x25b8, 0x25be, 0x25c6, 0x2713, 0x2715, 0x00b2, 0x00b3, 0x2070, 0x2074]
jobs = [  # (source, weight or None, output)
    ("Oxanium[wght].ttf", 500, "Oxanium-Medium.ttf"),
    ("Oxanium[wght].ttf", 700, "Oxanium-Bold.ttf"),
    ("JetBrainsMono[wght].ttf", 400, "JetBrainsMono-Regular.ttf"),
    ("SpaceGrotesk[wght].ttf", 400, "SpaceGrotesk-Regular.ttf"),
    ("SpaceGrotesk[wght].ttf", 600, "SpaceGrotesk-SemiBold.ttf"),
    ("IBMPlexMono-Regular.ttf", None, "IBMPlexMono-Regular.ttf"),
    ("GeistMono[wght].ttf", 400, "GeistMono-Regular.ttf"),
    ("Manrope[wght].ttf", 500, "Manrope-Medium.ttf"),
    ("Manrope[wght].ttf", 700, "Manrope-Bold.ttf"),
    ("FiraCode[wght].ttf", 400, "FiraCode-Regular.ttf"),
    ("IBMPlexSans[wdth,wght].ttf", 400, "IBMPlexSans-Regular.ttf"),
    ("IBMPlexSans[wdth,wght].ttf", 600, "IBMPlexSans-SemiBold.ttf"),
    ("Inter[opsz,wght].ttf", 400, "Inter-Regular.ttf"),
    ("Inter[opsz,wght].ttf", 600, "Inter-SemiBold.ttf"),
    ("SourceSerif4[opsz,wght].ttf", 600, "SourceSerif4-SemiBold.ttf"),
]
for s, w, o in jobs:
    if not os.path.exists(os.path.join(src, s)):
        continue  # only the sources that were downloaded are rebuilt
    f = TTFont(os.path.join(src, s))
    if w is not None and "fvar" in f:
        # Pin every axis: the weight asked for, the rest (optical size, width) at their defaults.
        axes = {a.axisTag: (w if a.axisTag == "wght" else a.defaultValue) for a in f["fvar"].axes}
        f = instancer.instantiateVariableFont(f, axes, updateFontNames=False)
    fam = o[:-4]
    for rec in f["name"].names:
        if rec.nameID in (1, 4, 16):
            rec.string = "FD2 " + fam
        elif rec.nameID == 6:
            rec.string = "FD2-" + fam
        elif rec.nameID in (2, 17):
            rec.string = "Regular"
    opts = subset.Options(); opts.layout_features = ["kern", "mark", "mkmk", "ccmp", "locl"] if "Mono" in o or "Fira" in o else ["*"]; opts.name_IDs = ["*"]; opts.notdef_outline = True
    opts.hinting = False
    sub = subset.Subsetter(opts); sub.populate(unicodes=UNI); sub.subset(f)
    p = os.path.join(out, o); f.save(p)
    cmap = f.getBestCmap()
    missing = "".join(c for c in NEED if ord(c) not in cmap)
    print(f"{o:28s} {os.path.getsize(p)//1024:4d} KB  missing: {missing or '-'}")
