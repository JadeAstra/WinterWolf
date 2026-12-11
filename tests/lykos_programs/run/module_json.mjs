// JSON modules: import ... with { type: "json" }, one record per file, static and import().
import data from "./_modules/data.json" with { type: "json" };
import { default as same } from "./_modules/data.json" with { type: "json" };
import * as ns from "./_modules/data.json" with { type: "json" };

console.log(data.name, data.list, data.nested, data === same, ns.default === data);
console.log(Object.keys(ns), Object.isExtensible(data));
data.added = "changeable";
const again = await import("./_modules/data.json", { with: { type: "json" } });
console.log(again.default === data, again.default.added);
for (const [label, load] of [
  ["no type", () => import("./_modules/data.json")],
  ["other type", () => import("./_modules/data.json", { with: { type: "css" } })],
  ["value not a string", () => import("./_modules/data.json", { with: { type: 1 } })],
  ["options not an object", () => import("./_modules/data.json", 5)],
  ["bad JSON", () => import("./_modules/bad.json", { with: { type: "json" } })],
]) {
  try {
    await load();
    console.log(label, "loaded");
  } catch (e) {
    console.log(label + ":", e.constructor.name, e.code ?? "");
  }
}
