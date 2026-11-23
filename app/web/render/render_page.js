// NIMB-101 offline WAV renderer page.  The audio comes from app/render/render.c,
// which calls the same engine.c as the firmware and the browser emulator.
import createModule from "./render_wasm.js";

const $ = (id) => document.getElementById(id);
const PHYSICAL_RATE = 44117;       // device: 750000/17 Hz; WAV headers need an integer
let Module, api, ready = false;
let lastUrl = null;

function setStatus(text) { $("status").textContent = text; }

function applyPatch(name)
{
  const clear = () => {
    for (let c = 0; c < 4; c++) for (let s = 0; s < 4; s++) api.fx(c, s, 0, 0, 0, 0, 0, 0);
  };
  if (name === "none") {
    clear();
  } else if (name === "delay") {
    clear();
    api.fx(1, 0, 20, 40, 90, 96, 0, 0);
  } else if (name === "filter") {
    clear();
    api.fx(0, 0, 19, 80, 0, 0, 0, 0);
  } else if (name === "dirt") {
    clear();
    api.fx(0, 0, 5, 80, -10, -10, 20, 0);   /* RODENT */
    api.fx(2, 0, 18, 80, 0, -8, 60, 0);     /* SUBFUZZ, with its sub octave */
  }
  api.apply();
}

function wavHeader(view, frames)
{
  const data = frames * 4;
  const put = (off, s) => { for (let i = 0; i < s.length; i++) view.setUint8(off + i, s.charCodeAt(i)); };
  put(0, "RIFF");
  view.setUint32(4, 36 + data, true);
  put(8, "WAVE");
  put(12, "fmt ");
  view.setUint32(16, 16, true);
  view.setUint16(20, 1, true);
  view.setUint16(22, 2, true);
  view.setUint32(24, PHYSICAL_RATE, true);
  view.setUint32(28, PHYSICAL_RATE * 4, true);
  view.setUint16(32, 4, true);
  view.setUint16(34, 16, true);
  put(36, "data");
  view.setUint32(40, data, true);
}

async function render()
{
  if (!ready) return;
  $("go").disabled = true;
  const seconds = Math.max(0.1, Math.min(120, Number($("seconds").value) || 10));
  const master = Math.max(0, Math.min(4096, Number($("master").value) || 4096));
  const strikeMs = Math.max(10, Number($("strike").value) || 500);
  const velocity = Math.max(1, Math.min(127, Number($("vel").value) || 100));
  const frames = Math.round(seconds * PHYSICAL_RATE);
  const strikeFrames = Math.max(1, Math.round(PHYSICAL_RATE * strikeMs / 1000));
  const buffer = new ArrayBuffer(44 + frames * 4);
  const view = new DataView(buffer);
  wavHeader(view, frames);
  const blockSize = api.block();
  const srcPtr = api.buffer() >> 2;
  let frame = 0, channel = 0, peak = 0, sumSq = 0, samples = 0;

  applyPatch($("patch").value);
  setStatus("Rendering " + seconds.toFixed(1) + " s...");

  while (frame < frames) {
    if (frame % strikeFrames === 0) {
      api.inject(channel & 3, velocity);
      channel++;
    }
    const n = Math.min(blockSize, frames - frame);
    api.render(n, master);
    const src = Module.HEAP32.subarray(srcPtr, srcPtr + n * 2);
    let off = 44 + frame * 4;
    for (let i = 0; i < src.length; i++) {
      const q = Math.max(-1, Math.min(1, src[i] / 8388608));
      view.setInt16(off, q < 0 ? q * 32768 : q * 32767, true);
      off += 2;
      const a = Math.abs(q);
      if (a > peak) peak = a;
      sumSq += q * q;
      samples++;
    }
    frame += n;
    if ((frame % 262144) < blockSize) {
      setStatus("Rendering " + (100 * frame / frames).toFixed(0) + "%...");
      await new Promise((resolve) => requestAnimationFrame(resolve));
    }
  }

  const wd = api.watchdog();
  const blob = new Blob([buffer], { type: "audio/wav" });
  if (lastUrl) URL.revokeObjectURL(lastUrl);
  lastUrl = URL.createObjectURL(blob);
  $("audio").src = lastUrl;
  $("download").href = lastUrl;
  $("download").download = "nimb-101-" + seconds.toFixed(0) + "s.wav";
  $("download").hidden = false;
  const rms = Math.sqrt(sumSq / Math.max(1, samples));
  const db = (v) => v > 0 ? (20 * Math.log10(v)).toFixed(1) + " dBFS" : "-inf dBFS";
  setStatus("Done. " + frames + " frames, " + api.mem() + " free pool blocks, " + wd +
            " watchdog events. Peak " + db(peak) + ", RMS " + db(rms) + ".");
  $("go").disabled = false;
}

createModule().then((m) => {
  Module = m;
  api = {
    init: m.cwrap("nimb_offline_init", null, []),
    apply: m.cwrap("nimb_offline_apply", null, []),
    fx: m.cwrap("nimb_offline_patch", null, ["number", "number", "number", "number", "number", "number", "number", "number"]),
    inject: m.cwrap("nimb_offline_inject", null, ["number", "number"]),
    render: m.cwrap("nimb_offline_render", null, ["number", "number"]),
    block: m.cwrap("nimb_offline_block", "number", []),
    buffer: m.cwrap("nimb_offline_buffer", "number", []),
    watchdog: m.cwrap("nimb_offline_watchdog", "number", []),
    mem: m.cwrap("nimb_offline_mem", "number", [])
  };
  api.init();
  ready = true;
  $("go").disabled = false;
  setStatus("Engine ready. " + api.block() + " output frames per block.");
}).catch((e) => {
  setStatus("Failed to load render_wasm.wasm: " + e);
});

$("go").addEventListener("click", () => { render().catch((e) => setStatus("Render failed: " + e)); });
