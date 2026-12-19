// atob and btoa, Event, CustomEvent and EventTarget, AbortController and AbortSignal, navigator,
// performance, and fetch's signal: what browsers and Node share (J7).
const show = (label, f) => { try { console.log(label, f()); } catch (e) { console.log(label, "threw", e.constructor.name, e.name, e.message, e.code ?? ""); } };

// atob and btoa
show("btoa", () => [btoa(""), btoa("h"), btoa("hi"), btoa("hi!"), btoa("ÿ\u0000\u0080"), btoa(12)]);
show("atob", () => [atob("aGk="), atob(" aG\tk\n= "), atob("aGk"), atob("aGkh"), atob(""), JSON.stringify(atob("/w=="))]);
let all = ""; for (let i = 0; i < 256; i++) all += String.fromCharCode(i);
show("round trip", () => atob(btoa(all)) === all);
for (const bad of ["a", "#", "ab=c", "a===", "ab=", "aGk=="]) show("atob " + JSON.stringify(bad), () => atob(bad));
show("btoa wide", () => btoa("Ā"));
show("atob none", () => atob());
show("lengths", () => [atob.length, btoa.length, atob.name]);

// Event
const e = new Event("x");
show("event", () => [e.type, e.bubbles, e.cancelable, e.composed, e.defaultPrevented, e.eventPhase, e.isTrusted, e.target, e.currentTarget, e.srcElement, e.returnValue, e.cancelBubble, String(e)]);
show("phases", () => [Event.NONE, Event.CAPTURING_PHASE, Event.AT_TARGET, Event.BUBBLING_PHASE]);
show("init", () => { const f = new Event("y", { bubbles: true, cancelable: 1, composed: "yes" }); return [f.bubbles, f.cancelable, f.composed]; });
show("timeStamp", () => typeof e.timeStamp === "number" && e.timeStamp >= 0 && e.timeStamp <= performance.now());
show("cancel", () => { const f = new Event("c", { cancelable: true }); f.preventDefault(); return [f.defaultPrevented, f.returnValue]; });
show("not cancelable", () => { const f = new Event("c"); f.preventDefault(); f.returnValue = false; return f.defaultPrevented; });
show("returnValue", () => { const f = new Event("r", { cancelable: true }); f.returnValue = false; return [f.defaultPrevented, f.returnValue]; });
show("cancelBubble", () => { const f = new Event("s"); f.cancelBubble = true; f.cancelBubble = false; return f.cancelBubble; });
show("initEvent", () => { const f = new Event("a"); f.initEvent("b", true, true); return [f.type, f.bubbles, f.cancelable]; });
show("composedPath", () => e.composedPath().length);
show("no new", () => Event("x"));
show("no type", () => new Event());
show("bad init", () => new Event("x", 5));
show("this", () => Event.prototype.preventDefault.call({}));
show("custom", () => { const c = new CustomEvent("c", { detail: { x: 1 } }); return [c.detail.x, c instanceof Event, String(c), new CustomEvent("d").detail, Object.getPrototypeOf(CustomEvent) === Event]; });
class MyEvent extends Event { constructor() { super("mine", { cancelable: true }); this.extra = 7; } }
show("subclass", () => { const m = new MyEvent(); return [m.type, m.cancelable, m.extra, m instanceof MyEvent, m instanceof Event]; });

// EventTarget
const t = new EventTarget();
const log = [];
t.addEventListener("x", function (ev) { log.push(["a", this === t, ev.target === t, ev.currentTarget === t, ev.eventPhase, ev.isTrusted]); });
t.addEventListener("x", { handleEvent(ev) { log.push(["obj", this !== t]); } });
const once = () => log.push("once");
t.addEventListener("x", once, { once: true });
t.addEventListener("x", once, { once: true });
show("dispatch", () => [t.dispatchEvent(new Event("x")), t.dispatchEvent(new Event("x")), JSON.stringify(log)]);
show("after", () => { const f = new Event("x"); t.dispatchEvent(f); return [f.eventPhase, f.currentTarget, f.target === t, f.composedPath().length]; });
log.length = 0;
const cap = () => log.push("cap"), plain = () => log.push("plain");
const u = new EventTarget();
u.addEventListener("k", cap, true);
u.addEventListener("k", plain);
u.addEventListener("k", cap, true);  // already there
u.addEventListener("k", cap, { capture: true });
show("capture and not", () => { u.dispatchEvent(new Event("k")); return log.join(); });
log.length = 0;
u.removeEventListener("k", cap);
show("removed the other", () => { u.dispatchEvent(new Event("k")); return log.join(); });
log.length = 0;
u.removeEventListener("k", cap, { capture: true });
u.removeEventListener("k", plain, false);
show("removed both", () => { u.dispatchEvent(new Event("k")); return log.length; });
const w = new EventTarget();
w.addEventListener("s", () => { log.push(1); });
w.addEventListener("s", (ev) => { log.push(2); ev.stopImmediatePropagation(); w.addEventListener("s", () => log.push("added")); });
w.addEventListener("s", () => { log.push(3); });
show("stopImmediatePropagation", () => { w.dispatchEvent(new Event("s")); return log.join(); });
log.length = 0;
const v = new EventTarget();
const second = () => log.push("second");
v.addEventListener("r", () => { log.push("first"); v.removeEventListener("r", second); });
v.addEventListener("r", second);
show("removed while dispatching", () => { v.dispatchEvent(new Event("r")); return log.join(); });
show("cancel through dispatch", () => { const f = new Event("p", { cancelable: true }); v.addEventListener("p", ev => ev.preventDefault()); return [v.dispatchEvent(f), f.defaultPrevented]; });
show("passive", () => { const f = new Event("q", { cancelable: true }); let seen; v.addEventListener("q", ev => { ev.preventDefault(); seen = ev.defaultPrevented; }, { passive: true }); return [v.dispatchEvent(f), seen, f.defaultPrevented]; });
show("again", () => { const f = new Event("a"); let inner; v.addEventListener("a", () => { try { v.dispatchEvent(f); } catch (x) { inner = x.message; } }); v.dispatchEvent(f); return inner; });
show("listener kinds", () => { v.addEventListener("z", null); v.addEventListener("z", undefined); v.addEventListener("z", {}); return "ok"; });
show("listener number", () => v.addEventListener("z", 5));
show("missing", () => v.addEventListener("z"));
show("dispatch string", () => v.dispatchEvent("x"));
show("this", () => EventTarget.prototype.addEventListener.call({}, "x", () => {}));
class Emitter extends EventTarget { fire(n) { return this.dispatchEvent(new CustomEvent("n", { detail: n })); } }
show("subclass", () => { const em = new Emitter(); let got; em.addEventListener("n", ev => { got = ev.detail; }); em.fire(9); return [got, em instanceof EventTarget, String(em)]; });
show("toString", () => [String(t), Object.prototype.toString.call(new Event("q"))]);

// AbortController and AbortSignal
const ac = new AbortController();
show("signal", () => [ac.signal.aborted, ac.signal.reason, ac.signal instanceof EventTarget, ac.signal.onabort]);
const order = [];
ac.signal.addEventListener("abort", (ev) => order.push(["first", ev.type, ev.isTrusted, ev.constructor.name]));
ac.signal.onabort = () => order.push("handler");
ac.signal.addEventListener("abort", () => order.push("last"));
ac.abort();
ac.abort("again");
show("aborted", () => [ac.signal.aborted, ac.signal.reason.name, ac.signal.reason.message, ac.signal.reason.code, ac.signal.reason instanceof DOMException, JSON.stringify(order)]);
show("throwIfAborted", () => ac.signal.throwIfAborted());
show("not aborted", () => new AbortController().signal.throwIfAborted());
show("reason given", () => { const c = new AbortController(); c.abort({ why: 1 }); return c.signal.reason.why; });
show("handler replaced", () => { const c = new AbortController(); const got = []; c.signal.onabort = () => got.push("one"); c.signal.onabort = () => got.push("two"); c.abort(); c.signal.onabort = null; return [got.join(), c.signal.onabort]; });
show("handler not a function", () => { const c = new AbortController(); c.signal.onabort = 5; return c.signal.onabort; });
show("handler false", () => { const c = new AbortController(); c.signal.onabort = () => false; let prevented; c.signal.addEventListener("abort", ev => { prevented = ev.defaultPrevented; }); c.abort(); return prevented; });
show("AbortSignal.abort", () => [AbortSignal.abort().reason.name, AbortSignal.abort(7).reason, AbortSignal.abort().aborted]);
show("new AbortSignal", () => new AbortSignal());
show("this", () => AbortSignal.prototype.throwIfAborted.call({}));
show("listener with a signal", () => {
  const got = []; const c = new AbortController(); const target = new EventTarget();
  target.addEventListener("h", () => got.push(1));
  target.addEventListener("h", () => got.push(2), { signal: c.signal });
  c.abort();
  target.addEventListener("h", () => got.push(3), { signal: c.signal });
  target.dispatchEvent(new Event("h"));
  return got.join();
});
show("bad signal", () => new EventTarget().addEventListener("h", () => {}, { signal: 1 }));
const a1 = new AbortController(), a2 = new AbortController();
const any = AbortSignal.any([a1.signal, a2.signal]);
const anyOfAny = AbortSignal.any([any]);
const anyLog = [];
any.onabort = () => anyLog.push(["any", any.reason]);
anyOfAny.onabort = () => anyLog.push(["any of any", anyOfAny.reason]);
a2.signal.onabort = () => anyLog.push(["source", a2.signal.reason]);
a2.abort("why");
a1.abort("later");
show("any", () => [any.aborted, any.reason, anyOfAny.reason, JSON.stringify(anyLog)]);
show("any aborted", () => AbortSignal.any([new AbortController().signal, AbortSignal.abort("first")]).reason);
show("any empty", () => AbortSignal.any([]).aborted);
show("any bad", () => AbortSignal.any([1]));
show("toString", () => [String(ac), String(ac.signal)]);
show("no new", () => AbortController());
const timed = AbortSignal.timeout(10);
timed.onabort = () => console.log("timeout", timed.reason.name, timed.reason.message, timed.reason.code);
const timedLong = AbortSignal.timeout(0);
setTimeout(() => console.log("timeout 0", timedLong.aborted), 40);
show("timeout bad", () => AbortSignal.timeout(-1));

// navigator
show("navigator", () => [typeof navigator, navigator.hardwareConcurrency > 0, Number.isInteger(navigator.hardwareConcurrency), navigator.language, navigator.languages,
  typeof navigator.userAgent, typeof navigator.platform, Object.getOwnPropertyNames(Object.getPrototypeOf(navigator)).filter(k => k !== "locks").sort()]);
show("new Navigator", () => new Navigator());

// performance
show("performance", () => [String(performance), performance instanceof EventTarget, typeof performance.now(), performance.now() >= 0, performance.timeOrigin > 1.7e12]);
show("now grows", () => { const a = performance.now(); let s = 0; for (let i = 0; i < 1e5; i++) s += i; return performance.now() >= a; });
const m = performance.mark("a", { detail: { n: 1 } });
show("mark", () => [m.name, m.entryType, typeof m.startTime, m.duration, m.detail.n, String(m), JSON.stringify(Object.keys(m.toJSON())), m instanceof PerformanceEntry]);
performance.mark("b");
const me = performance.measure("ab", "a", "b");
show("measure", () => [me.entryType, me.duration >= 0, me.detail, String(me), me.startTime === m.startTime]);
show("measure options", () => { const x = performance.measure("o", { start: 10, end: 25, detail: "d" }); return [x.startTime, x.duration, x.detail]; });
show("measure duration", () => { const x = performance.measure("od", { start: 5, duration: 3 }); return [x.startTime, x.duration]; });
show("mark startTime", () => performance.mark("early", { startTime: 1.5 }).startTime);
show("entries", () => [performance.getEntries().map(e => e.name).join(), performance.getEntriesByType("mark").length, performance.getEntriesByName("ab").length, performance.getEntriesByName("ab", "mark").length]);
show("no mark", () => performance.measure("x", "nope"));
show("new PerformanceEntry", () => new PerformanceEntry());
show("new PerformanceMark", () => { const x = new PerformanceMark("q", { detail: [1] }); return [x.entryType, x.detail, performance.getEntriesByName("q").length]; });
show("new PerformanceMeasure", () => new PerformanceMeasure());
performance.clearMarks("a");
show("clearMarks a", () => performance.getEntriesByType("mark").map(e => e.name).join());
performance.clearMarks();
performance.clearMeasures("ab");
show("clearMeasures ab", () => performance.getEntriesByType("measure").map(e => e.name).join());
performance.clearMeasures();
show("cleared", () => performance.getEntries().length);
show("mark none", () => performance.mark());
show("Performance", () => [typeof Performance, Object.prototype.toString.call(performance)]);
show("new Performance", () => new Performance());

// fetch's signal
show("Request signal", () => { const r = new Request("https://example.com/"); return [r.signal instanceof AbortSignal, r.signal.aborted]; });
show("Request bad signal", () => new Request("https://example.com/", { signal: 5 }));
const pre = new AbortController(); pre.abort();
show("Request aborted", () => { const r = new Request("https://example.com/", { signal: pre.signal }); return [r.signal.aborted, r.signal === pre.signal, r.signal.reason.name]; });
fetch("data:text/plain,hi", { signal: pre.signal }).then(() => console.log("fetch got"), e => console.log("fetch rejected", e.name, e.message));
const during = new AbortController();
const p = fetch("data:text/plain,hi", { signal: during.signal });
during.abort("mine");
p.then(x => x.text()).then(text => console.log("fetch text", text), e => console.log("fetch rejected while running", e));
fetch(new Request("https://example.com/", { signal: pre.signal })).then(() => console.log("got3"), e => console.log("fetch Request rejected", e.name));
fetch("data:text/plain,whole", { signal: new AbortController().signal }).then(x => x.text()).then(text => console.log("fetch not aborted", text));
// A timer to the end, so that Node, whose timeout signals keep nothing going, waits for them as ww does.
setTimeout(() => console.log("end"), 80);

// A listener's options read in Node's order, a null listener's too; removeEventListener reads only capture.
{
  const et = new EventTarget();
  for (const listener of [null, () => {}]) {
    try { et.addEventListener("foo", listener, { signal: null }); console.log("no throw"); } catch (e) { console.log(e.name, e.code, e.message); }
  }
  let read = [];
  const options = {
    get passive() { read.push("passive"); return false; }, get capture() { read.push("capture"); return false; },
    get once() { read.push("once"); return false; }, get signal() { read.push("signal"); return undefined; },
  };
  et.addEventListener("a", () => {}, options);
  console.log("add read", read.join());
  read = [];
  et.removeEventListener("a", () => {}, options);
  console.log("remove read", read.join());
}
