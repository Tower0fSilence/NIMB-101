#!/usr/bin/env python3
"""Bundle the built browser emulator into one downloadable, offline HTML file.

The normal emulator page loads app.wasm, AudioWorklet modules, page parts,
screen-reader words and fonts as separate files.  This script inlines the
current build into a single self-contained page that works from file://.

    python tools/make_offline_test_html.py

The built page is written to nimb-101-offline-test.html at the repository root
and copied to app/build/emu/offline-test.html for local HTTP smoke tests.
"""
import base64
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EMU = ROOT / "app" / "build" / "emu"


def b64(path: Path) -> str:
    return base64.b64encode(path.read_bytes()).decode("ascii")


def strip_exports(src: str) -> str:
    return "\n".join(line[7:] if line.startswith("export ") else line
                     for line in src.splitlines())


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def js_string(src: str) -> str:
    """A JSON string literal, safe to paste into an inline <script>."""
    return json.dumps(src, ensure_ascii=True).replace("</", "<\\/")


# Fonts: keep the fixed identity by embedding the four Barlow woff2 files.
css = read(EMU / "fonts" / "fonts.css")
for name in ("Barlow-400.woff2", "Barlow-600.woff2",
             "BarlowSemiCondensed-600.woff2", "BarlowSemiCondensed-700.woff2"):
    css = css.replace(f"url({name})",
                      f"url(data:font/woff2;base64,{b64(EMU / 'fonts' / name)})")

# Screen-reader word expansion, as a classic Function returning its exports.
words_src = strip_exports(read(EMU / "reader" / "words.js"))
words_pair = (
    "const wordsMod = new Function(" + js_string(words_src) +
    " + '\\nreturn { spoken, WORDS_MAX, WORD_MAX, wordsOf };')();\n"
    "window.__NIMB_WORDS__ = wordsMod;\n"
)

# Page-side parts.  The original app.js imports three modules; bundling them
# as Functions keeps the same attach/message behaviour without a server.
parts_src = strip_exports(read(EMU / "parts" / "parts.js"))
midi_src = strip_exports(read(EMU / "parts" / "midi.js"))
port_src = "const { toDevice, fromDevice } = midiMod;\n" + strip_exports(
    "\n".join(line for line in read(EMU / "parts" / "port.js").splitlines()
              if not line.startswith("import ")))
app_src = "\n".join(line for line in read(EMU / "app.js").splitlines()
                    if not line.startswith("import "))
app_src = app_src.replace(
    "export const { attach, message } = compose({ midi, port }, own,",
    "const { attach, message } = partsMod.compose({ midi: midiMod, port: portMod }, own,")
parts_pair = (
    "const partsMod = new Function(" + js_string(parts_src) +
    " + '\\nreturn { compose };')();\n"
    "const midiMod = new Function(" + js_string(midi_src) +
    " + '\\nreturn { toDevice, fromDevice, message, attach };')();\n"
    "const portMod = new Function('midiMod', " + js_string(port_src) +
    " + '\\nreturn { CHANNEL, attach };')(midiMod);\n"
    "const appMod = new Function('partsMod', 'midiMod', 'portMod', " +
    js_string(app_src) + " + '\\nreturn { attach, message };')"
    "(partsMod, midiMod, portMod);\n"
    "window.__NIMB_APP_PART__ = appMod;\n"
)

# Worklet side: the app worklet imports these three parts, then index.html
# loads worklet.js.  Concatenate in exactly that order into one Blob module.
worklet_src = "\n\n".join(read(EMU / p) for p in (
    "parts/parts_worklet.js", "parts/resample_worklet.js",
    "parts/midi_worklet.js", "worklet.js"))

wasm_b64 = b64(EMU / "app.wasm")
words_json_b64 = b64(EMU / "words" / "8d46d18ee5.json")

bundle = f"""<script>
/* Self-contained NIMB-101 browser test bundle.  All assets below come from
 * app/build/emu; no file or network fetch is needed after download. */
const WORKLET_SRC = {js_string(worklet_src)};
const WASM_B64 = "{wasm_b64}";
window.__NIMB_WASM__ = Uint8Array.from(atob(WASM_B64), (c) => c.charCodeAt(0)).buffer;
window.__NIMB_WORDS_JSON__ = JSON.parse(atob("{words_json_b64}"));
window.__NIMB_WORKLET_URL__ = URL.createObjectURL(new Blob([WORKLET_SRC], {{ type: "text/javascript" }}));
{words_pair}
{parts_pair}
</script>
"""

html = read(EMU / "index.html")
html = html.replace('<link rel="stylesheet" href="../fonts/fonts.css">',
                    "<style>\n" + css + "\n</style>")
html = html.replace("<title>nimb-101 in the browser</title>",
                    "<title>nimb-101 — offline user test</title>")
html = html.replace('<script>\n"use strict";', bundle + '<script>\n"use strict";', 1)
html = html.replace(
    'const wordsLib = import("./reader/words.js").then((m) => { spoken = m.spoken; return m; }).catch(() => null);',
    'const wordsLib = Promise.resolve(window.__NIMB_WORDS__).then((m) => { spoken = m.spoken; return m; }).catch(() => null);')
old_load_words = """async function loadWords(link) {
  const file = (link.match(/[^/]+\\.json$/) || [""])[0];
  const lib = await wordsLib;
  if (!lib || !file) return [];
  for (const url of [`../words/${file}`, link]) {
    try {
      const r = await fetch(url);
      if (r.ok) return lib.wordsOf(await r.json());
    } catch { /* offline, or not published yet: the next */ }
  }
  return [];
}"""
new_load_words = """async function loadWords(link) {
  const lib = await wordsLib;
  if (!lib || !window.__NIMB_WORDS_JSON__) return [];
  return lib.wordsOf(window.__NIMB_WORDS_JSON__);
}"""
assert old_load_words in html, "loadWords() did not match the built page"
html = html.replace(old_load_words, new_load_words)
html = html.replace(
    'if (!ttsReady) ttsReady = import("./reader/tts.js").then((m) => m.createTTS())',
    'if (!ttsReady) ttsReady = Promise.reject(new Error("no bundled voice"))')
old_switch = """const [wasm] = await Promise.all([fetch("app.wasm").then((r) => { if (!r.ok) throw new Error(`app.wasm: ${r.status}`); return r.arrayBuffer(); }),
                                      ac.audioWorklet.addModule("app_worklet.js").catch(() => {})
                                        .then(() => ac.audioWorklet.addModule("worklet.js"))]);"""
new_switch = """const [wasm] = await Promise.all([Promise.resolve(window.__NIMB_WASM__.slice(0)),
                                      ac.audioWorklet.addModule(window.__NIMB_WORKLET_URL__)]);"""
assert old_switch in html, "switchOn() asset loading did not match the built page"
html = html.replace(old_switch, new_switch)
html = html.replace('appPart = await import("./app.js").catch(() => null);',
                    'appPart = window.__NIMB_APP_PART__ || null;')

# The built-in eSpeak voice loads its own WASM and is deliberately not bundled.
# Make the user-facing note explicit rather than silently failing.
html = html.replace("System screen reader", "System screen reader (recommended offline)")
html = html.replace("Built-in voice", "Built-in voice (online build only)")

out = ROOT / "nimb-101-offline-test.html"
out.write_text(html, encoding="utf-8")
serve_copy = EMU / "offline-test.html"
serve_copy.write_text(html, encoding="utf-8")
print(f"Wrote {out} ({out.stat().st_size} bytes)")
print(f"Wrote {serve_copy} ({serve_copy.stat().st_size} bytes)")
