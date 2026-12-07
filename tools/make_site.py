#!/usr/bin/env python3
"""Build NIMB-101's site (front page, installer, backup, companion, manual,
emulator, cheat sheet) into site/ (or the OUT argument).

    python tools/make_site.py [VERSION] [OUT_DIR]

With a release package in app/build/*.fwsc (tools/build.py app --release X.Y)
this is fm1-base's make_site.py plus the cheat sheet and the webapp manifest.
Without one it still builds everything else, with the install page explaining
how to build and flash the package from a terminal.

The emulator (app/build/emu) must exist first: run build-web.cmd.
"""
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / "app"
BASE = ROOT.parent / "fm1-base"
sys.path.insert(0, str(BASE / "tools"))
import make_site as ms  # noqa: E402  (fm1-base's site builder)


def post(out: Path) -> None:
    """The pieces fm1-base's make_site does not know: cheat sheet + webapp manifest/icons."""
    cheat = APP / "site" / "cheatsheet.html"
    if cheat.exists():
        (out / "cheat").mkdir(parents=True, exist_ok=True)
        shutil.copy(cheat, out / "cheat" / "index.html")
    manual_dir = out / "manual"
    if manual_dir.is_dir():
        # the manual page links its two register documents by file name
        for doc in ("EFFECT_REFERENCES.md", "EXPANDED_PARAMETER_MAPPING.md"):
            src = APP / "docs" / doc
            if src.exists():
                shutil.copy(src, manual_dir / doc)
    manifest = {
        "name": "NIMB-101", "short_name": "NIMB-101", "start_url": "emu/", "scope": "./",
        "display": "standalone", "background_color": "#0c0914", "theme_color": "#0c0914",
        "description": "A no-input mixing board for the FM-1, in the browser.",
        "icons": [
            {"src": "icon-192.png", "sizes": "192x192", "type": "image/png"},
            {"src": "icon-512.png", "sizes": "512x512", "type": "image/png", "purpose": "any maskable"},
        ],
    }
    (out / "manifest.webmanifest").write_text(
        __import__("json").dumps(manifest, indent=2) + "\n", encoding="utf-8")
    try:
        from PIL import Image, ImageDraw

        def icon(size):
            im = Image.new("RGB", (size, size), (12, 9, 20))
            d = ImageDraw.Draw(im)
            for i in range(4):
                x = int(size * (0.17 + i * 0.19))
                w = int(size * 0.07)
                d.rectangle([x, size * 0.16, x + w, size * 0.84], fill=(173, 203, 211))
                cap_y = int(size * (0.32 + 0.09 * i))
                d.rectangle([x - size * 0.03, cap_y, x + w + size * 0.03, cap_y + size * 0.08],
                            fill=(214, 120, 216))
            return im

        icon(512).save(out / "icon-512.png")
        icon(512).resize((192, 192)).save(out / "icon-192.png")
    except ImportError:
        print("site: Pillow not available: icons skipped (manifest still written)")
    index = out / "index.html"
    if index.exists():
        # manual_html.py writes Latin-1; keep the round-trip in the same encoding
        html = index.read_text(encoding="latin-1")
        # the page template's home link assumes a page one level down; the
        # front page sits at the site root, where ../ would escape the site
        html = html.replace('<a class="home" href="../">', '<a class="home" href="./">')
        link = '<link rel="manifest" href="manifest.webmanifest"><meta name="theme-color" content="#0c0914">'
        if "manifest.webmanifest" not in html and "</head>" in html:
            html = html.replace("</head>", link + "</head>", 1)
        index.write_text(html, encoding="latin-1")


def fallback(out: Path, version: str) -> None:
    """Everything make_site builds except the package-driven installer/firmware pages."""
    conf = ms.read_conf(APP / "fm1.toml")
    conf.setdefault("name", APP.name)
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    landing = APP / "site" / "landing.md"
    filled = out / "_landing.md"
    filled.write_text(landing.read_text(encoding="utf-8")
                      .replace("{{VERSION}}", version).replace("{{PKG}}", ""), encoding="utf-8")
    ms.page(filled, out / "index.html", conf, True)
    filled.unlink()
    if (APP / "site" / "img").is_dir():
        shutil.copytree(APP / "site" / "img", out / "img")
    manual = APP / "docs" / "MANUAL.md"
    if manual.exists():
        (out / "manual").mkdir()
        ms.page(manual, out / "manual" / "index.html", conf, False)
        if (APP / "docs" / "img").is_dir():
            shutil.copytree(APP / "docs" / "img", out / "manual" / "img")
    shutil.copytree(APP / "build" / "emu", out / "emu")
    shutil.copytree(ms.SRC / "web" / "fonts", out / "fonts", dirs_exist_ok=True)
    if (APP / "web" / "words").is_dir():
        shutil.copytree(APP / "web" / "words", out / "words")
    for p, h in ms.tool_pages(APP, conf).items():
        (out / p).parent.mkdir(parents=True, exist_ok=True)
        (out / p).write_text(h, encoding="utf-8")
    (out / "install").mkdir(parents=True)
    html = (APP / "site" / "install.html").read_text(encoding="utf-8")
    html = html.replace("{{NAME}}", conf["name"]).replace("{{VERSION}}", version)
    (out / "install" / "index.html").write_text(html, encoding="utf-8")
    (out / ".nojekyll").write_text("")
    print(f"site: {out}: index.html, install/ (no package yet), manual/, emu/, words/, backup/, companion/, cheat/")


def main(version="0.1.0", out=None):
    out = Path(out) if out else ROOT / "site"
    emu = APP / "build" / "emu" / "app.wasm"
    if not emu.exists():
        raise SystemExit(f"no {emu}: run build-web.cmd first")
    pkgs = sorted((APP / "build").glob("*.fwsc"))
    if pkgs:
        pkg = pkgs[-1]
        ver = pkg.stem.split("-", 1)[-1] if "-" in pkg.stem else version
        # pkg.stem is like nimb-101-0.1: the version is after the LAST '-' group
        stem = pkg.stem
        ver = stem[len("nimb-101-"):] if stem.startswith("nimb-101-") else version
        ms.main(APP, pkg, ver, out)
        print(f"site: installer package {pkg.name} included")
    else:
        fallback(out, version)
        print("site: no release package in app/build: install page explains the terminal route")
    post(out)
    print(f"site: cheat sheet + webapp manifest added under {out}")


if __name__ == "__main__":
    args = sys.argv[1:]
    main(args[0] if args else "0.1.0", args[1] if len(args) > 1 else None)
