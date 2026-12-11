// using and await using: resources disposed of in reverse, however a scope ends.
const log = [];
function res(name, fail) {
  return { name, [Symbol.dispose]() { log.push("dispose " + name); if (fail) throw new Error("fail " + name); } };
}
function scoped() {
  using a = res("a"), b = res("b");
  log.push("body");
  return a.name + b.name;
}
console.log(scoped(), log.splice(0).join(", "));
for (let i = 0; i < 3; i++) {
  using r = res("loop" + i);
  if (i === 1) continue;
  if (i === 2) break;
  log.push("turn " + i);
}
console.log(log.splice(0).join(", "));
for (using x of [res("x1"), res("x2")]) log.push("in " + x.name);
console.log(log.splice(0).join(", "));
try { using a = res("a", true); throw new Error("body"); } catch (e) {
  console.log(e.constructor.name, e.message, e.error.message, e.suppressed.message);
}
try { using a = res("a", true), b = res("b", true); } catch (e) {
  console.log(e.name, e.error.message, e.suppressed.message, log.splice(0).join(", "));
}
try { using z = 42; } catch (e) { console.log(e.constructor.name, e.message); }
const stack = new DisposableStack();
stack.defer(() => log.push("deferred"));
const adopted = stack.adopt({ id: 7 }, v => log.push("adopted " + v.id));
stack.use(res("used"));
const moved = stack.move();
console.log(stack.disposed, moved.disposed);
moved.dispose();
console.log(log.splice(0).join(", "), moved.disposed, adopted.id);
try { stack.defer(() => {}); } catch (e) { console.log(e.constructor.name, e.message); }
function* gen() { using g = res("gen"); yield 1; yield 2; }
for (const v of gen()) { log.push("got " + v); break; }
console.log(log.splice(0).join(", "));
const err = new SuppressedError(new Error("new"), new Error("old"), "both");
console.log(err.message, err.error.message, err.suppressed.message, err instanceof Error, Object.keys(err));
(async () => {
  {
    await using a = { async [Symbol.asyncDispose]() { log.push("async a"); } };
    await using b = null;
    using c = res("c");
    log.push("async body");
  }
  console.log(log.splice(0).join(", "));
  const as = new AsyncDisposableStack();
  as.defer(async () => { log.push("deferred async"); });
  as.use(res("sync in async"));
  await as.disposeAsync();
  console.log(log.splice(0).join(", "), as.disposed);
  for await (await using w of [res("w")]) log.push("in w");
  console.log(log.splice(0).join(", "));
})();
