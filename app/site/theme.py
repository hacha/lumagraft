# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 hacha
# Puts Lumagraft's colours (theme.css: the screen's black, its amber, its buttons' light blue) last in the <head>
# of every page of a site made by fm1-base's tools/make_site.py and app/site/pages.py, with its fonts, the tab's icon
# and the card a shared link shows; and on a page with contents, the contents again beside the text (shown on a wide window, the section in view marked).
#   python3 app/site/theme.py SITE_DIR          (as ./site.sh does)
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
MARK = "<!-- lumagraft theme -->"
FONTS = ('<link rel="preconnect" href="https://fonts.googleapis.com">\n'
         '<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>\n'
         '<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Barlow+Semi+Condensed:wght@500;600;700'
         '&family=IBM+Plex+Sans:wght@400;600&family=Noto+Sans+JP:wght@400;700&display=swap">\n')
# the tab's icon: a source folded into four, amber on blue (drawn here, in the page itself: no file to find from each
# folder)
LEAF = "<path d='M16 15C10 14 7 10 6 6c4 1 8 4 9 10z' fill='#ffb340'/><path d='M15 15c-3-1-5-3-6-6 3 1 5 3 6 6z' fill='#fff1d6'/>"
ICON = ("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'><rect width='32' height='32' rx='6' fill='#0a0c12'/>"
        "<path d='M16 3l13 13-13 13L3 16z' fill='#1d4f86'/><path d='M16 8l8 8-8 8-8-8z' fill='#5ac8ff'/>"
        + "".join(f"<g transform='rotate({a} 16 16)'>{LEAF}</g>" for a in (0, 90, 180, 270)) + "</svg>")
ICON_LINK = '<link rel="icon" href="data:image/svg+xml,' + ICON.replace("#", "%23") + '">\n'
HERE_JS = """<script>
(() => {  // the contents beside the text: the section in view
  const links = [...document.querySelectorAll('aside.toc a')];
  const heads = links.map(a => document.getElementById(a.hash.slice(1))).filter(Boolean);
  if (!heads.length) return;
  const mark = () => {
    let i = 0;
    heads.forEach((h, j) => { if (h.getBoundingClientRect().top < innerHeight * .3) i = j; });
    links.forEach((a, j) => a.classList.toggle('here', j === i));
  };
  addEventListener('scroll', mark, {passive: true}); mark();
})();
</script>
"""


def side_contents(html):
    """the contents (base's nav.contents in the text) copied into an <aside> beside <main>"""
    m = re.search(r'<nav class="contents" aria-label="([^"]+)"><h2 id="contents">([^<]+)</h2>(.*?)</nav>', html, re.S)
    if not m or '<div class="page">' not in html:
        return html
    items = re.sub(r'(<a href="#s(\d+)">)', r'\1<span class="n">\2</span>', m.group(3))
    aside = f'<aside class="toc" aria-label="{m.group(1)}"><h2>{m.group(2)}</h2>{items}</aside>\n'
    html = html.replace('<div class="page">', '<div class="page has-toc">', 1)
    html = html.replace('<main id="content"', aside + '<main id="content"', 1)
    return html.replace("</body>", HERE_JS + "</body>", 1)


def share(html, rel, conf):
    """a link to the page shown as a card where it is shared: its title, its description (else the firmware's), the
    screen while playing (for a page on the site's address, fm1.toml's site)"""
    site = conf.get("site")
    if not site or 'property="og:' in html:
        return ""
    title = re.search(r"<title>([^<]*)</title>", html)
    desc = re.search(r'<meta name="description" content="([^"]*)"', html)
    desc = desc.group(1) if desc else conf.get("description", "").replace("&", "&amp;").replace('"', "&quot;")
    url = site + (rel[:-len("index.html")] if rel.endswith("index.html") else rel)
    return ('<meta property="og:type" content="website">\n<meta property="og:site_name" content="LUMAGRAFT">\n'
            f'<meta property="og:title" content="{title.group(1) if title else "LUMAGRAFT"}">\n'
            f'<meta property="og:description" content="{desc}">\n<meta property="og:url" content="{url}">\n'
            f'<meta property="og:image" content="{site}manual/img/screen-playing.png">\n'
            '<meta property="og:image:width" content="240">\n<meta property="og:image:height" content="240">\n'
            '<meta name="twitter:card" content="summary">\n')


def read_conf():
    """fm1.toml's site and description (one-line strings)"""
    text = (HERE.parent / "fm1.toml").read_text(encoding="utf-8")
    return {k: m.group(1) for k in ("site", "description")
            for m in [re.search(rf'^{k}\s*=\s*"([^"]*)"', text, re.M)] if m}


def main(site):
    css = (HERE / "theme.css").read_text(encoding="utf-8")
    conf = read_conf()
    for p in sorted(Path(site).rglob("*.html")):
        html = p.read_text(encoding="utf-8")
        if MARK in html:
            continue
        i = html.find("</head>")
        if i < 0:
            raise SystemExit(f"theme.py: {p}: no </head>")
        rel = p.relative_to(site).as_posix()
        icon = "" if 'rel="icon"' in html else ICON_LINK
        html = html[:i] + f"{MARK}\n{icon}{share(html, rel, conf)}{FONTS}<style>\n{css}</style>\n" + html[i:]
        p.write_text(side_contents(html), encoding="utf-8")
        print(f"theme: {p}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: python3 app/site/theme.py SITE_DIR")
    main(sys.argv[1])
