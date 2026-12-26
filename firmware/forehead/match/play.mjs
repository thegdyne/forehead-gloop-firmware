// A made-up performer plays the sketch without a browser. Everything done, heard and shown goes in a file for match.cpp.
import fs from "fs";
const [, , page, out, seedText, secondsText] = process.argv;
let html = fs.readFileSync(page, "utf8"), script = html.slice(html.lastIndexOf("<script>") + 8, html.lastIndexOf("</script>"));
const swap = (a, b) => { if (script.split(a).length !== 2) throw new Error("the sketch has changed, not found once: " + a); script = script.replace(a, () => b); };
swap('send({t:"load",v:loop0});', "eng.attach(makeFx(RATE,EFFECTS));");
swap("const x=ip<0?0:input[ip];", "const x=ip<0?0:input[ip];HEARD.push(x);");
swap("gates();if(len)for(const h of heads)aim(h)}", "for(let j=0;j<4;j++)sig[j]=Math.fround(sig[j]);JACKS.push(...sig);gates();if(len)for(const h of heads)aim(h)}");
swap("show();requestAnimationFrame(frame);\n}", "show();requestAnimationFrame(frame);TEST={turnEnc,click,S,send,px,dl,dr,cables};\n}");
let clock = 0, dice = 0, next = null, timers = [], id = 0;
globalThis.EFFECTS = Buffer.from(html.match(/<script id="effects" type="text\/plain">([^<]*)/)[1], "base64");
globalThis.HEARD = []; globalThis.JACKS = []; globalThis.TEST = null;
const roll = s => { s ^= s << 13; s ^= s >>> 17; s ^= s << 5; return s >>> 0 };
dice = 1; Math.random = () => (dice = roll(dice)) / 4294967296;
let own = +seedText * 7919 + 1; const rnd = () => (own = roll(own)) / 4294967296, pick = a => a[Math.floor(rnd() * a.length)];
const made = {}, element = () => { const on = {}; return { on, dataset: {}, style: {}, setAttribute() {}, getAttribute() {}, insertAdjacentHTML() {}, querySelector: () => element(), focus() {}, setPointerCapture() {},
  addEventListener(k, f) { (on[k] ||= []).push(f) }, getContext: () => ({ createImageData: (w, h) => ({ data: new Uint8Array(w * h * 4) }), putImageData() {} }) } };
globalThis.document = { getElementById: k => made[k] ||= element() };
globalThis.localStorage = { getItem: () => null, setItem() {} };
Object.defineProperty(globalThis, "performance", { value: { now: () => clock } });
globalThis.requestAnimationFrame = f => { next = f };
globalThis.setTimeout = (f, d) => { timers.push({ f, at: clock + d, id: ++id }); return id };
globalThis.clearTimeout = k => { timers = timers.filter(t => t.id !== k) };
(0, eval)(script);
const T = globalThis.TEST, N = 480, frames = Math.floor(+secondsText * 100);
// Made-up speech: words of different lengths and loudness, pauses, and now and then a bang.
const talk = new Float32Array(48000 * 40); for (let t = .2; t < 39;) { const d = .1 + rnd() * .4, bang = rnd() < .03, g = bang ? .9 : .03 + .15 * rnd(), f = 90 + 60 * rnd(), s = Math.floor(t * 48000), m = Math.floor(d * 48000);
  for (let i = 0; i < m && s + i < talk.length; i++) talk[s + i] = g * Math.sin(Math.PI * i / m) * (Math.sin(2 * Math.PI * f * i / 48000) + .4 * Math.sin(2 * Math.PI * 5 * f * i / 48000)); t += d + (rnd() < .2 ? .6 : .07) }
T.S.input = talk; T.send({ t: "input", v: talk });
const file = fs.openSync(out, "w"), w = a => fs.writeSync(file, Buffer.from(a.buffer, a.byteOffset, a.byteLength));
w(new Int32Array([frames, N]));
let knob = 0, speed = 0, turning = 0, held = 0, nextRecord = 30;
for (let k = 0; k < frames; k++) {
  clock = (k + 1) * 10; const did = [];
  const act = (type, i, v) => { did.push(type, i, v); if (type === 1) T.turnEnc(i, v); else if (type === 2) T.click(i); else if (type === 3) { T.S.vol[i] = v; T.send({ t: "vol", i, v }) }
    else if (type === 4) made.rec.onclick(); else if (type === 5) (v ? made.clear.on.pointerdown : made.clear.on.pointerup).forEach(f => f());
    else if (type === 6) made.jset.onclick(); else if (type === 8) made.trig.onclick(); else if (type === 7) { T.S.jack[i] = ["off", "slow", "chaos", "fast", "slow2", "notes", "trig"][v]; T.send({ t: "jack", i, v: T.S.jack[i] }) } };
  if (turning > 0) { turning--; if (k % 3 === 0) act(1, knob, speed) }
  else if (rnd() < .03) { knob = Math.floor(rnd() * 4); speed = pick([1, 1, 2, 3, 6, 12, 30]) * pick([1, -1]); turning = Math.floor(10 + rnd() * 120) }
  if (rnd() < .014) act(2, Math.floor(rnd() * 4), 0);
  if (rnd() < .01) act(3, Math.floor(rnd() * 4), Math.fround(pick([0, .3, .5, .5, .7, 1])));
  if (k === nextRecord) { act(4, 0, 0); nextRecord = k + Math.floor(pick([5, 80, 400, 900, 1800]) + rnd() * 100) }
  if (held > 0) { if (--held === 0) act(5, 0, 0) } else if (rnd() < .0016) { act(5, 0, 1); held = pick([30, 110, 130]) }
  if (rnd() < .006) act(6, 0, 0);
  if (rnd() < .004) act(8, 0, 0);
  if (rnd() < .002) act(7, Math.floor(rnd() * 4), Math.floor(rnd() * 7));
  const due = timers.filter(t => t.at <= clock); timers = timers.filter(t => t.at > clock); due.forEach(t => t.f());
  globalThis.HEARD.length = globalThis.JACKS.length = 0;
  const f = next; if (k === 0) { /* the sketch's own clock starts one step back */ } f(clock);
  if (HEARD.length !== N) throw new Error("frame " + k + " made " + HEARD.length + " samples");
  w(new Int32Array([did.length / 3])); w(new Float64Array(did)); w(new Float32Array(HEARD)); w(new Float32Array(JACKS)); w(T.dl.subarray(0, N)); w(T.dr.subarray(0, N)); w(T.px);
}
fs.closeSync(file);
