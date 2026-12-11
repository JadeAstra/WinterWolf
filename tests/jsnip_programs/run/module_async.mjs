// Top-level await across modules, and import(): a namespace the same as a static import's, an
// error a module throws given to every import of it, a file that is not there.
import { derived } from "./_modules/uses_slow.mjs";
import { quick } from "./_modules/quick.mjs";
import * as quickNs from "./_modules/quick.mjs";

console.log("main sees", derived, quick);
const ns = await import("./_modules/quick.mjs");
console.log(ns === quickNs, ns.quick);
const again = await import("./_modules/" + "quick.mjs");
console.log(again === ns);

for (let i = 0; i < 2; i++) {
  try {
    await import("./_modules/broken.mjs");
  } catch (e) {
    console.log("import " + i + ":", e.constructor.name, e.message);
  }
}
try {
  await import("./_modules/not_there.mjs");
} catch (e) {
  console.log(e.code);
}
try {
  await import("no-such-package");
} catch (e) {
  console.log(e.code);
}
const p = import("./_modules/quick.mjs");
console.log(p instanceof Promise);
await 0;
for await (const x of [Promise.resolve("for await"), "at the top"]) console.log(x);
console.log("main ends");
