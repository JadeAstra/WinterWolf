// Modules: imports of every kind, live bindings, re-exports, the namespace object, import.meta.
import makeDefault, { count, bump, Circle, PI2, label, seven, "the number" as theNumber, double, fromMore } from "./_modules/shapes.mjs";
import * as shapes from "./_modules/shapes.mjs";
import moreDefault, * as more from "./_modules/more.mjs";

console.log("main starts");
console.log(makeDefault(), makeDefault.name);
console.log(count, bump(), count, bump(), shapes.count);
console.log(new Circle(2).area().toFixed(3), PI2.toFixed(3), label, seven, theNumber);
console.log(double(21), fromMore, moreDefault);
console.log(shapes.more === more, shapes.double === more.twice);
console.log(Object.keys(shapes));
console.log(Reflect.ownKeys(more));
console.log(Object.prototype.toString.call(shapes), Object.getPrototypeOf(shapes), Object.isExtensible(shapes));
console.log(JSON.stringify(Object.getOwnPropertyDescriptor(shapes, "label")));
console.log("default" in more, "nothing" in more, shapes.nothing);
try { shapes.label = "changed"; } catch (e) { console.log(e.constructor.name); }
try { delete shapes.label; } catch (e) { console.log(e.constructor.name); }
console.log(Reflect.set(shapes, "label", 1), Reflect.deleteProperty(shapes, "nothing"), Reflect.defineProperty(shapes, "label", { value: "shapes" }));
try { count = 5; } catch (e) { console.log(e.constructor.name, e.message); }
console.log(typeof import.meta, Object.getPrototypeOf(import.meta), import.meta.url.startsWith("file:///"), import.meta.url.endsWith("/modules.mjs"));
console.log(import.meta.filename.endsWith("modules.mjs"), import.meta.main, import.meta.resolve("./_modules/more.mjs").endsWith("/_modules/more.mjs"));
console.log(typeof this, (() => typeof this)());
export const exportedFromMain = 1;
