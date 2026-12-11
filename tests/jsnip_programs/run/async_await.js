// Async functions: their order, their errors, and await in every place an expression goes.
const sleep = (ms, v) => new Promise((r) => setTimeout(() => r(v), ms));

async function fetchUser(id) {
  await sleep(1);
  if (id < 0) throw new TypeError("bad id " + id);
  return { id, name: "user" + id };
}

class Store {
  #cache = new Map();
  async get(id) {
    if (this.#cache.has(id)) return this.#cache.get(id);
    const u = await fetchUser(id);
    this.#cache.set(id, u);
    return u;
  }
  static async make() { await null; return new Store(); }
}

const arrow = async (x) => (await x) * 3;

async function main() {
  const store = await Store.make();
  console.log(await store.get(1), await store.get(1));
  try {
    await store.get(-1);
  } catch (e) {
    console.log("caught:", e.name, e.message);
  } finally {
    console.log("finally after await");
  }
  console.log(await arrow(Promise.resolve(7)));
  const users = await Promise.all([1, 2, 3].map((i) => store.get(i)));
  console.log(users.map((u) => u.name).join(" "));
  let total = 0;
  for (const n of [1, 2, 3]) total += await sleep(1, n);
  console.log("total", total);
  const { a = await sleep(1, "dflt") } = {};
  console.log(a, `t:${await 1}`, (await 0) || "zero", [await 1, ...(await [2, 3])]);
  const order = [];
  const first = (async () => { order.push(1); await null; order.push(3); })();
  order.push(2);
  await first;
  console.log(order.join(""));
  const results = await Promise.allSettled([fetchUser(4), fetchUser(-2)]);
  console.log(results.map((r) => r.status).join(","));
  return "main done";
}

console.log("before main");
main().then(console.log, (e) => console.log("main failed", e));
console.log("after main started");
