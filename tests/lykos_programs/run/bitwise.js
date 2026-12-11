// Numbers as 32-bit integers: bitwise operators, shifts, ToInt32 and ToUint32.
console.log(5 & 3, 5 | 3, 5 ^ 3, ~5, ~-1, ~~3.7, ~~-3.7, 1 << 31, 1 << 32, 1 << 33, -1 >>> 0, -1 >>> 28, -16 >> 2, -16 >>> 2);
console.log(2 ** 32 | 0, (2 ** 31) | 0, 4294967295 | 0, 1e21 | 0, NaN | 0, Infinity | 0, -0 | 0, 3.99 | 0, "12" | 0, "0x1f" | 0, [] | 0, [7] | 0, null | 0);
console.log(0xff, 0o17, 0b1011, 1_000_000, 0.1 + 0.2, (0.1 + 0.2).toFixed(2), 2 ** 53 + 1, Number.MAX_SAFE_INTEGER, -(2 ** 31) >> 31);
let x = 7; x <<= 2; x |= 1; x ^= 0xf; x >>= 1; x >>>= 0; x &= 6;
console.log(x, (123456789 * 987654321) | 0, Math.imul(123456789, 987654321), 0xdeadbeef >>> 0, 0xdeadbeef | 0, (0xdeadbeef >> 16) & 0xffff);
const crc = (s) => { let c = -1; for (const ch of s) { c ^= ch.charCodeAt(0); for (let k = 0; k < 8; k++) c = c & 1 ? (c >>> 1) ^ 0xedb88320 : c >>> 1; } return (c ^ -1) >>> 0; };
console.log(crc("hello"), crc("The quick brown fox").toString(16));
console.log(5n & 3n, 5n | 3n, ~5n, 1n << 70n, -8n >> 1n, typeof (1n << 3n));
