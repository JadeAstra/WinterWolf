// Sorting algorithms written out, checked against Array.prototype.sort, with a seeded random generator.
let seed = 12345;
const rand = () => { seed = (seed * 1103515245 + 12345) % 2147483648; return seed / 2147483648; };
const data = Array.from({ length: 40 }, () => Math.floor(rand() * 100));
const bubble = (xs) => { const a = [...xs]; for (let i = 0; i < a.length; i++) for (let j = 0; j < a.length - i - 1; j++) if (a[j] > a[j + 1]) [a[j], a[j + 1]] = [a[j + 1], a[j]]; return a; };
const insertion = (xs) => { const a = [...xs]; for (let i = 1; i < a.length; i++) { const v = a[i]; let j = i - 1; while (j >= 0 && a[j] > v) { a[j + 1] = a[j]; j--; } a[j + 1] = v; } return a; };
const merge = (xs) => { if (xs.length < 2) return xs; const m = xs.length >> 1, l = merge(xs.slice(0, m)), r = merge(xs.slice(m)); const out = []; while (l.length && r.length) out.push(l[0] <= r[0] ? l.shift() : r.shift()); return [...out, ...l, ...r]; };
const quick = ([p, ...rest]) => p === undefined ? [] : [...quick(rest.filter(x => x < p)), p, ...quick(rest.filter(x => x >= p))];
function heap(xs) { const a = [...xs], n = a.length; const down = (i, size) => { for (;;) { let m = i; const l = 2 * i + 1, r = l + 1; if (l < size && a[l] > a[m]) m = l; if (r < size && a[r] > a[m]) m = r; if (m === i) return; [a[i], a[m]] = [a[m], a[i]]; i = m; } }; for (let i = (n >> 1) - 1; i >= 0; i--) down(i, n); for (let e = n - 1; e > 0; e--) { [a[0], a[e]] = [a[e], a[0]]; down(0, e); } return a; }
const counting = (xs) => { const counts = new Array(100).fill(0); xs.forEach(x => counts[x]++); return counts.flatMap((c, v) => new Array(c).fill(v)); };
const expected = [...data].sort((a, b) => a - b);
for (const [name, f] of Object.entries({ bubble, insertion, merge, quick, heap, counting })) console.log(name.padEnd(9), f(data).join(",") === expected.join(","));
console.log(data.slice(0, 10), expected.slice(-5));
const people = [["ann", 30], ["bob", 25], ["cy", 30], ["di", 25], ["ed", 35]];
console.log(people.sort((a, b) => b[1] - a[1] || a[0].localeCompare(b[0])).map(p => p.join(":")).join(" "));
const binarySearch = (a, x) => { let lo = 0, hi = a.length - 1; while (lo <= hi) { const mid = (lo + hi) >>> 1; if (a[mid] === x) return mid; if (a[mid] < x) lo = mid + 1; else hi = mid - 1; } return -(lo + 1); };
console.log(binarySearch(expected, expected[17]) >= 0, binarySearch([1, 3, 5], 4), ["10", "9", "1"].sort(), [3, 1, 2].sort().reverse());
