import { value } from "./slow.mjs";
console.log("uses_slow sees", value);
export const derived = value + "!";
