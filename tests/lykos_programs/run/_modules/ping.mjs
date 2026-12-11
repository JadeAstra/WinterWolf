// A cycle with pong.mjs: each calls the other's hoisted function; pong reads ping's let before
// ping has run, in its dead zone.
import { pong, pongReady } from "./pong.mjs";
export function ping(n) { return n <= 0 ? "ping done" : pong(n - 1); }
export let pingReady = "ping ready";
console.log("ping runs:", pongReady, ping(3));
