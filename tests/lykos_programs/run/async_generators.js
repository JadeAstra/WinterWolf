// Async generators and for await: streams of values that arrive later.
const tick = (v) => new Promise((r) => setTimeout(() => r(v), 1));

async function* countdown(n) {
  try {
    while (n > 0) yield await tick(n--);
    return "liftoff";
  } finally {
    console.log("countdown cleaned up");
  }
}

async function* mapAsync(source, f) {
  for await (const v of source) yield f(v);
}

async function* merged() {
  yield* countdown(2);
  yield* ["sync", Promise.resolve("awaited")];
}

const lines = {
  [Symbol.asyncIterator]() {
    const data = ["alpha", "beta", "gamma"];
    let i = 0;
    return {
      next: () => tick({ value: data[i], done: i++ >= data.length }),
      return: () => { console.log("lines closed early"); return Promise.resolve({ done: true }); },
    };
  },
};

(async () => {
  for await (const v of countdown(3)) console.log("tick", v);
  for await (const v of mapAsync(countdown(2), (x) => x * 10)) console.log("mapped", v);
  console.log(await Array.fromAsync?.(merged()) ?? "no fromAsync");
  for await (const line of lines) {
    if (line === "beta") break;
    console.log("line", line);
  }
  const g = countdown(5);
  console.log(await g.next(), await g.return("stopped"), await g.next());
  const h = countdown(1);
  const all = await Promise.all([h.next(), h.next(), h.next()]);
  console.log(JSON.stringify(all));
  try {
    for await (const x of [Promise.reject(new Error("rejected value"))]) console.log(x);
  } catch (e) {
    console.log("loop threw", e.message);
  }
  console.log(Object.prototype.toString.call(countdown(1)), typeof countdown(1)[Symbol.asyncIterator]);
})();
