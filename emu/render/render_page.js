// NIMB-101 offline WAV renderer page.  The audio comes from app/render/render.c,
// which calls the same engine.c as the firmware and the browser emulator.
import createModule from "./render_wasm.js?v=n4zero43";

const $ = (id) => document.getElementById(id);
const PHYSICAL_RATE = 44100;       // the NIMB core's own rate; WAV headers use the same integer
let Module, api, ready = false;
let lastUrl = null;

function setStatus(text) { $("status").textContent = text; }

function applyPatch(name)
{
  /* The panel has up to eight stored controls; legacy patches only fill four. */
  const fx = (c, s, t, p0, p1, p2, p3, p4 = 0, p5 = 0, p6 = 0, p7 = 0, byp = 0) =>
    api.fx(c, s, t, p0, p1, p2, p3, p4, p5, p6, p7, byp);
  const clear = () => {
    for (let c = 0; c < 4; c++) for (let s = 0; s < 4; s++) fx(c, s, 0, 0, 0, 0, 0);
  };
  if (name === "default") {
    api.init();                 // restore the firmware's own insert chain
  } else if (name === "none") {
    clear();
  } else if (name === "delay") {
    clear();
    fx(1, 0, 21, 40, 90, 96, 0);     /* Boss DM-2 */
  } else if (name === "phase") {
    clear();
    fx(0, 0, 19, 20, 0, 0, 0);       /* MXR Phase 90 */
  } else if (name === "dirt") {
    clear();
    fx(0, 0, 5, 80, -10, -10, 20);   /* Pro Co RAT */
    fx(2, 0, 18, -8, 0, 0, 80);      /* Boss FZ-2, FUZZ II fixed */
  } else if (name === "reverb") {
    clear();
    fx(0, 0, 26, 64, 64, 96, 0);     /* RV-6 HALL: TIME, TONE, E.LEVEL */
  } else if (name === "ring") {
    clear();
    fx(0, 0, 76, 64, 0, 64, 96, 64, 0, 0); /* MF-102: FREQ/RATE/LFO/MIX/DRIVE/SIN/LO */
  } else if (name === "spring") {
    clear();
    fx(0, 0, 95, 96, 96, 64, 64, 0, 0, 0); /* True Spring short tank */
  }
  api.apply();
}

function applyRenderSettings()
{
  for (let c = 0; c < 4; c++) {
    const v = Number(document.getElementById("loop_t" + c).value) || 150;
    api.loopTime(c, Math.max(32, Math.min(3072, v)));
  }
  api.drift(
    Number(document.getElementById("drift_depth").value) || 0,
    Number(document.getElementById("drift_rate").value) || 0,
    Number(document.getElementById("drift_mode").value) || 0,
    Number(document.getElementById("unit_noise").value) || 0,
    document.getElementById("os_enable").checked ? 1 : 0
  );
  api.seed(Number(document.getElementById("seed").value) || 0x4E494D31);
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
  const excitation = $("excitation").value;
  const frames = Math.round(seconds * PHYSICAL_RATE);
  const strikeFrames = Math.max(1, Math.round(PHYSICAL_RATE * strikeMs / 1000));
  const buffer = new ArrayBuffer(44 + frames * 4);
  const view = new DataView(buffer);
  wavHeader(view, frames);
  const blockSize = api.block();
  const srcPtr = api.buffer() >> 2;
  let frame = 0, channel = 0, peak = 0, sumSq = 0, samples = 0;
  let winSq = 0, winN = 0;
  const winRms = [];
  let hpPrevX = 0, hpPrevY = 0, hpSq = 0, monoSq = 0;
  const hpA = 1 / (1 + 2 * Math.PI * 6000 / PHYSICAL_RATE);

  applyPatch($("patch").value);
  if ($("loop_override").checked) {
    const v = (id) => Math.max(-127, Math.min(127, Number($(id).value) || 0));
    api.loop(v("loop_gain"), v("loop_low"), v("loop_mid"), v("loop_high"),
             v("loop_self"), v("loop_cross"), v("loop_out"));
  }
  // Optional measurement hook: [[low, mid, high], ...] applied after the loop.
  if (Array.isArray(window.nimbRenderEq)) {
    window.nimbRenderEq.forEach((e, c) => { if (e) api.eq(c, e[0], e[1], e[2]); });
  }
  applyRenderSettings();
  if (typeof window.nimbRenderSetup === "function") window.nimbRenderSetup(api);
  setStatus("Rendering " + seconds.toFixed(1) + " s...");

  while (frame < frames) {
    if (excitation === "single" && frame === 0) {
      api.inject(0, velocity);
    } else if (excitation === "periodic" && frame % strikeFrames === 0) {
      api.inject(channel & 3, velocity);
      channel++;
    }
    const n = Math.min(blockSize, frames - frame);
    api.render(n, master);
    const src = Module.HEAP32.subarray(srcPtr, srcPtr + n * 2);
    let off = 44 + frame * 4;
    for (let i = 0; i < src.length; i += 2) {
      const ql = Math.max(-1, Math.min(1, src[i] / 8388608));
      const qr = Math.max(-1, Math.min(1, src[i + 1] / 8388608));
      view.setInt16(off, ql < 0 ? ql * 32768 : ql * 32767, true);
      view.setInt16(off + 2, qr < 0 ? qr * 32768 : qr * 32767, true);
      off += 4;
      const a = Math.max(Math.abs(ql), Math.abs(qr));
      if (a > peak) peak = a;
      sumSq += ql * ql + qr * qr;
      samples += 2;

      // A cheap high-band share meter.  It is not a spectrum, but it catches
      // the shaped 16-bit hiss that peak/RMS alone looked past in E2.
      const mono = (ql + qr) * 0.5;
      const hy = hpA * (hpPrevY + mono - hpPrevX);
      hpPrevX = mono;
      hpPrevY = hy;
      hpSq += hy * hy;
      monoSq += mono * mono;

      winSq += ql * ql + qr * qr;
      winN += 2;
      if (winN >= 2 * PHYSICAL_RATE) {
        winRms.push(Math.sqrt(winSq / winN));
        winSq = 0;
        winN = 0;
      }
    }
    frame += n;
    if ((frame % 262144) < blockSize) {
      setStatus("Rendering " + (100 * frame / frames).toFixed(0) + "%...");
      await new Promise((resolve) => setTimeout(resolve, 0));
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
  if (winN) winRms.push(Math.sqrt(winSq / winN));
  const rms = Math.sqrt(sumSq / Math.max(1, samples));
  const db = (v) => v > 0 ? (20 * Math.log10(v)).toFixed(1) + " dBFS" : "-inf dBFS";
  const growth = winRms.length > 1 ? (20 * Math.log10((winRms[winRms.length - 1] || 1e-9) /
                                    (winRms[0] || 1e-9))).toFixed(1) + " dB" : "n/a";
  const hf = db(Math.sqrt(hpSq / Math.max(monoSq, 1e-12)));
  setStatus("Done. " + frames + " frames, " + api.mem() + " free pool blocks, " + wd +
            " watchdog events, growth mask " + api.growth() + ". Peak " + db(peak) + ", RMS " + db(rms) +
            ". RMS/s: " + winRms.slice(0, 10).map(db).join(" -> ") +
            " (growth " + growth + "). >6 kHz share " + hf +
            ". Excitation: " + excitation + ".");
  $("go").disabled = false;
}

createModule({ locateFile: (p) => p + "?v=n4zero43" }).then((m) => {
  Module = m;
  window.nimbModule = m;          // measurement hooks: HEAP access for quick sweeps
  api = {
    init: m.cwrap("nimb_offline_init", null, []),
    apply: m.cwrap("nimb_offline_apply", null, []),
    fx: m.cwrap("nimb_offline_patch", null, ["number", "number", "number", "number", "number", "number", "number", "number", "number", "number", "number", "number"]),
    loop: m.cwrap("nimb_offline_loop", null, ["number", "number", "number", "number", "number", "number", "number"]),
    eq: m.cwrap("nimb_offline_eq", null, ["number", "number", "number", "number"]),
    loopTime: m.cwrap("nimb_offline_loop_time", null, ["number", "number"]),
    mute: m.cwrap("nimb_offline_mute", null, ["number", "number"]),
    drift: m.cwrap("nimb_offline_drift", null, ["number", "number", "number", "number", "number"]),
    seed: m.cwrap("nimb_offline_seed", null, ["number"]),
    growth: m.cwrap("nimb_offline_growth", "number", []),
    debug: () => {
      const p = m.cwrap("nimb_offline_debug", "number", [])();
      return Array.from(new Float32Array(m.HEAP32.buffer, p, 16));
    },
    inject: m.cwrap("nimb_offline_inject", null, ["number", "number"]),
    render: m.cwrap("nimb_offline_render", null, ["number", "number"]),
    block: m.cwrap("nimb_offline_block", "number", []),
    buffer: m.cwrap("nimb_offline_buffer", "number", []),
    watchdog: m.cwrap("nimb_offline_watchdog", "number", []),
    mem: m.cwrap("nimb_offline_mem", "number", []),
    settings: () => {
      const p = m.cwrap("nimb_offline_settings", "number", [])();
      const n = m.cwrap("nimb_offline_settings_size", "number", [])();
      const view = new DataView(m.HEAP32.buffer);
      const out = [];
      for (let i = 0; i < n; i++) out.push(view.getUint8(p + i));
      return out;
    }
  };
  api.init();
  window.nimbRenderApi = api;       // measurement hooks for automated sweeps
  ready = true;
  $("go").disabled = false;
  setStatus("Engine ready. " + api.block() + " output frames per block.");
}).catch((e) => {
  setStatus("Failed to load render_wasm.wasm: " + e);
});

$("go").addEventListener("click", () => { render().catch((e) => setStatus("Render failed: " + e)); });
