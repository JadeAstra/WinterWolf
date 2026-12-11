// BigInt arithmetic: big factorials, powers, division rounding, mixed comparisons, conversion, BigInt.asIntN.
const fact = (n) => n <= 1n ? 1n : n * fact(n - 1n);
console.log(fact(30n), fact(52n).toString().length, 2n ** 100n, (-2n) ** 63n, 10n ** 30n / 7n, 10n ** 30n % 7n);
console.log(7n / 2n, -7n / 2n, 7n % -2n, -7n % 2n, 0n === -0n, 5n > 4, 5n == 5, 5n === 5, 2n < 2.5, 10n > 9.99, [3n, 1, 2n].sort(), typeof 0n);
console.log(BigInt(123), BigInt("0x1f"), BigInt("  42  "), BigInt(true), BigInt(Number.MAX_SAFE_INTEGER) + 2n, BigInt.asIntN(8, 255n), BigInt.asUintN(8, -1n), BigInt.asIntN(64, 2n ** 63n));
console.log((255n).toString(2), (-255n).toString(16), Number(2n ** 64n), parseInt("99999999999999999999") === Number(99999999999999999999n), String(10n ** 21n), `${-1n}`);
console.log(1n << 64n, (1n << 64n) >> 63n, -1n >> 100n, 6n & 3n, 6n | 3n, 6n ^ 3n, ~0n, -(-5n), 0n ? "truthy" : "falsy");
for (const bad of [() => BigInt(1.5), () => BigInt("1.5"), () => 1n + 1, () => Math.max(1n), () => +1n, () => 1n / 0n, () => BigInt(Symbol()), () => 2n ** -1n]) {
  try { bad(); } catch (e) { console.log(e.constructor.name + ": " + e.message); }
}
const gcd = (a, b) => b ? gcd(b, a % b) : a;
const modpow = (b, e, m) => { let r = 1n; b %= m; while (e > 0n) { if (e & 1n) r = r * b % m; b = b * b % m; e >>= 1n; } return r; };
console.log(gcd(2n ** 64n - 1n, 2n ** 32n - 1n), modpow(3n, 10n ** 18n, 1000000007n), modpow(2n, 127n, 2n ** 127n - 1n));
let x = 1n; x += 2n; x *= 10n; x -= 1n; x **= 2n; x %= 1000n; console.log(x, x++, x, --x);
console.log(JSON.stringify({ n: Number(5n) }), [1n, 2n].includes(2n), new Array(3).fill(0n).map((v, i) => v + BigInt(i)), Object(1n) instanceof BigInt);
