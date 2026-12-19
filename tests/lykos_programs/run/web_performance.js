// performance's marks and measures as Node gives them: PerformanceObserver (entryTypes, type with
// buffered, takeRecords, disconnect), supportedEntryTypes, and the TypeErrors of mark's and
// measure's options.
function show(label, f) {
  try {
    const r = f();
    console.log(label, "ok", r === undefined ? "" : typeof r);
  } catch (e) {
    console.log(label, e.name, e.code, e.message);
  }
}
// supportedEntryTypes: Node lists its own kinds beside these.
console.log(["mark", "measure"].every(t => PerformanceObserver.supportedEntryTypes.includes(t)), Object.isFrozen(PerformanceObserver.supportedEntryTypes));
show("no new", () => PerformanceObserver(() => {}));
show("no callback", () => new PerformanceObserver(1));
const before = performance.mark("before", { startTime: 1 });
const seen = [];
const all = new PerformanceObserver((list, observer) => {
  seen.push(...list.getEntries().map(e => e.entryType + " " + e.name));
  console.log("observer", observer === all, list.getEntriesByType("mark").length, list.getEntriesByName("m1").length, String(list));
});
all.observe({ entryTypes: ["mark", "measure", "nothing"] });
const buffered = new PerformanceObserver(list => console.log("buffered", list.getEntries().map(e => e.name).join()));
buffered.observe({ type: "mark", buffered: true });
show("both", () => all.observe({ entryTypes: ["mark"], type: "mark" }));
show("neither", () => all.observe({}));
show("mixed", () => all.observe({ type: "mark" }));
performance.mark("m1", { startTime: 5, detail: { a: 1 } });
performance.mark("m2", { startTime: 9 });
const m = performance.measure("between", "m1", "m2");
console.log(m.startTime, m.duration);
const taker = new PerformanceObserver(() => console.log("taker called"));
taker.observe({ type: "measure" });
performance.measure("taken", { start: 1, end: 4 });
console.log("taken", taker.takeRecords().map(e => e.name).join(), taker.takeRecords().length);
taker.disconnect();
show("mark number", () => performance.mark("x", 123));
show("new mark string", () => new PerformanceMark("x", "s"));
show("mark negative", () => performance.mark("x", { startTime: -1 }));
show("options and end", () => performance.measure("x", { start: 2 }, 12));
show("options and end mark", () => performance.measure("x", { start: 2 }, "m1"));
show("negative start", () => performance.measure("x", { start: -1 }));
show("all three", () => performance.measure("x", { start: 1, end: 3, duration: 2 }));
show("empty options", () => performance.measure("x", {}, "m2"));
console.log(performance.getEntriesByName("x", "measure")[0].startTime, performance.getEntriesByName("x", "measure")[0].duration);
show("no mark", () => performance.measure("x", "nomark"));
setTimeout(() => {
  console.log("seen", seen.join("; "));
  all.disconnect();
  performance.mark("after");
  setTimeout(() => console.log("after disconnect", seen.length), 5);
}, 10);
