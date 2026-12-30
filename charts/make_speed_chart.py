#!/usr/bin/env python3
"""make_speed_chart.py - the README's chart: how long a game waits for the sdcard on each cart.
    python3 make_speed_chart.py        -> speed_light.svg, speed_dark.svg (and the README's table on the screen)
Every speed is one read off a console's screen (the page is named beside it); a time in the chart is the file's size
divided by that speed, or multiplied from the measured write, so it is a sum and not a measurement of the game itself."""

READ = [                       # cart, KB/s (KB = 1,024 bytes), where it was measured
    ("CD-ROM, 1x", 150, "the CD-ROM standard"),
    ("X7", 939, "writeprobe, run 5E20"),
    ("X5", 932, "writeprobe, run 5E20"),
    ("X3", 944, "xseries/x3probe, run 5E62 (the same test on a Genesis with no 32X)"),
    ("PRO", 5070, "medpro, the bulk copy into the cart's memory"),
]
GAMES = [                      # game, what is read, bytes
    ("DOOM", "all of DOOM.WAD, 3.8 MB", 4024057),
    ("Tomb Raider", "a big level (Natla's Mines), 1.9 MB", 2025372),
    ("Diablo", "DevilutionX: a dungeon level (level 9), 1.6 MB", 1657116),
    ("Tomb Raider", "the first level (Caves), 1.5 MB", 1539784),
]
avg = lambda *v: sum(v) / len(v)
W8_X7 = avg(32.9, 31.9, 33.0)  # ms for 8 KB written, 16 sectors one by one: writeprobe, run 5E20, three runs on the X7
W8_X5 = 40.8                   # the same on the X5, one run (another make of sdcard)
W8_X3 = 59.4                   # the same on the X3, one run (the card took its time once: its 32 KB went at 223 KB/s, 36 ms for 8)
W8_PRO = (avg(5, 6), avg(19, 20), avg(3, 6))   # to open the file, write 8 KB, close it: writeprobe, run 5E21, two runs
SAVE_KB = 4                    # what Tomb Raider writes for a save
WRITE = [("CD-ROM, 1x", None, "cannot be written"),
         ("X7", W8_X7 * SAVE_KB / 8, None),
         ("X5", W8_X5 * SAVE_KB / 8, None),
         ("X3", W8_X3 * SAVE_KB / 8, None),
         ("PRO", W8_PRO[0] + W8_PRO[1] * SAVE_KB / 8 + W8_PRO[2], None)]

THEME = {
    "light": dict(bg="#ffffff", ink="#191919", ink2="#666666", grid="#e4e4e4", cd="#9a9a9a", X7="#00b894", X5="#f47230", X3="#b0489e", PRO="#257de0"),
    "dark":  dict(bg="#191919", ink="#efefef", ink2="#9c9c9c", grid="#363636", cd="#7d7d7d", X7="#00a888", X5="#e76624", X3="#c0559f", PRO="#338ced"),
}
FONT = "-apple-system,BlinkMacSystemFont,'Segoe UI',Helvetica,Arial,sans-serif"
W, X0, PX = 880, 132, 640
BAR, STEP = 18, 24


def bar(x, y, w, h, fill):     # square at the baseline, round at the data's end
    r = min(4, w / 2)
    return ('<path d="M%.1f %.1fh%.1fa%.1f %.1f 0 0 1 %.1f %.1fv%.1fa%.1f %.1f 0 0 1 %.1f %.1fh%.1fz" fill="%s"/>'
            % (x, y, w - r, r, r, r, r, h - 2 * r, r, r, -r, r, -(w - r), fill))


def text(x, y, s, fill, size=13, weight=400, anchor="start"):
    return '<text x="%.1f" y="%.1f" font-size="%d" font-weight="%d" text-anchor="%s" fill="%s">%s</text>' % (x, y, size, weight, anchor, fill, s)


def secs(v):
    return ("%.0f s" % v) if v >= 9.95 else ("%.1f s" % v)


def make(mode):
    c = THEME[mode]
    color = {"CD-ROM, 1x": c["cd"], "X7": c["X7"], "X5": c["X5"], "X3": c["X3"], "PRO": c["PRO"]}
    o = []
    y = 34
    o.append(text(24, y, "How long the game waits for the sdcard", c["ink"], 20, 600))
    y += 22
    o.append(text(24, y, "Seconds to read a file. Shorter is better.", c["ink2"], 13))
    y += 26
    smax = 28.0
    body = []
    for g, what, size in GAMES:
        y += 18
        body.append('<text x="24" y="%d" font-size="14" fill="%s"><tspan font-weight="600">%s</tspan><tspan dx="10" fill="%s">%s</tspan></text>' % (y, c["ink"], g, c["ink2"], what))
        y += 10
        for s in range(0, 26, 5):
            x = X0 + s / smax * PX
            o.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-width="1"/>' % (x, y - 3, x, y + len(READ) * STEP - 3, c["grid"]))
        for name, kbs, _ in READ:
            t = size / 1024 / kbs
            body.append(text(X0 - 10, y + 13.5, name, c["ink"], 13, 400, "end"))
            body.append(bar(X0, y, max(3, t / smax * PX), BAR, color[name]))
            body.append(text(X0 + max(3, t / smax * PX) + 8, y + 13.5, secs(t), c["ink"], 13, 600))
            y += STEP
        y += 14
    y -= 6
    for s in range(0, 26, 5):
        x = X0 + s / smax * PX
        o.append(text(x, y + 10, "%d s" % s, c["ink2"], 12, 400, "middle"))
    o += body
    y += 58
    o.append(text(24, y, "And to write a save", c["ink"], 20, 600))
    y += 22
    o.append(text(24, y, "Milliseconds to write Tomb Raider's 4 KB save into its file. Much shorter than the times above: 1,000 ms = 1 s.", c["ink2"], 13))
    y += 18
    wtop = y
    wmax = 34.0
    body = []
    for name, ms, note in WRITE:
        body.append(text(X0 - 10, y + 13.5, name + (note if ms is not None and note else ""), c["ink"], 13, 400, "end"))
        if ms is None:
            body.append(text(X0 + 8, y + 13.5, note, c["ink2"], 13))
        else:
            body.append(bar(X0, y, ms / wmax * PX, BAR, color[name]))
            body.append(text(X0 + ms / wmax * PX + 8, y + 13.5, "%d ms" % int(ms + 0.5), c["ink"], 13, 600))
        y += STEP
    o.append('<line x1="%d" y1="%.1f" x2="%d" y2="%.1f" stroke="%s" stroke-width="1"/>' % (X0, wtop - 4, X0, y, c["grid"]))
    o += body
    H = y + 18
    desc = "Bar chart. " + " ".join("%s, %s: %s." % (g, what, ", ".join("%s %s" % (n, secs(size / 1024 / k)) for n, k, _ in READ)) for g, what, size in GAMES)
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" role="img" font-family="%s">\n<title>sdcard read and write times by cart</title>\n<desc>%s</desc>\n'
            '<rect width="%d" height="%d" rx="8" fill="%s"/>\n' % (W, H, W, H, FONT, desc, W, H, c["bg"])) + "\n".join(o) + "\n</svg>\n"


for m in THEME:
    open("speed_%s.svg" % m, "w").write(make(m))
print("| What the game reads | " + " | ".join(n for n, _, _ in READ) + " |\n|---|" + "---|" * len(READ))
for g, what, size in GAMES:
    print("| **%s**: %s | " % (g, what) + " | ".join(("%.0f s" % (size / 1024 / k)) if size / 1024 / k >= 9.95 else ("%.1f s" % (size / 1024 / k)) for _, k, _ in READ) + " |")
