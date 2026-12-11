// Exports of every kind, for modules.mjs.
export let count = 0;
export const PI2 = Math.PI * 2;
export var label = "shapes";
export function bump() { count += 1; return count; }
export class Circle {
  constructor(r) { this.r = r; }
  area() { return Math.PI * this.r * this.r; }
}
export default function () { return "anonymous default"; }
const hidden = 7;
export { hidden as seven, hidden as "the number" };
export * from "./more.mjs";
export * as more from "./more.mjs";
export { twice as double } from "./more.mjs";
console.log("shapes evaluated, count", count);
