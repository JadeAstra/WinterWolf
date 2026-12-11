// A module whose code takes a remainder (%): JSnip once gave the module's own record that name.
export default function gcd(a, b) { return b === 0 ? a : gcd(b, a % b); }
export const odd = (n) => n % 2 === 1;
export const where = import.meta.url.endsWith("remainder.mjs");
