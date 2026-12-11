import { ping, pingReady } from "./ping.mjs";
export function pong(n) { return n <= 0 ? "pong done" : ping(n - 1); }
export let pongReady = "pong ready";
console.log("pong runs first:", ping(2));
try {
  console.log(pingReady);
} catch (e) {
  console.log(e.constructor.name + ": " + e.message);
}
try {
  console.log(typeof pingReady);
} catch (e) {
  console.log("typeof too: " + e.constructor.name);
}
