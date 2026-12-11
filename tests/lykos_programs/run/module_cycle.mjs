// Modules in a cycle, and a module importing itself.
import { ping, pingReady } from "./_modules/ping.mjs";
import * as self from "./module_cycle.mjs";
export const mine = "mine";
console.log("main:", ping(4), pingReady);
console.log(self.mine, Object.keys(self));
