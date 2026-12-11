// Numbers in arrays: matrices, a determinant, Gaussian elimination, primes, gcd, statistics.
const mul = (A, B) => A.map(row => B[0].map((_, j) => row.reduce((s, x, k) => s + x * B[k][j], 0)));
const transpose = (A) => A[0].map((_, j) => A.map(r => r[j]));
const det = (A) => A.length === 1 ? A[0][0] : A[0].reduce((s, x, j) => s + (j % 2 ? -1 : 1) * x * det(A.slice(1).map(r => r.filter((_, k) => k !== j))), 0);
const A = [[2, 1, 3], [0, -1, 4], [5, 2, 1]], B = [[1, 0], [0, 1], [2, 3]];
console.log(mul(A, B), transpose(B), det(A), det([[1, 2], [3, 4]]));
function solve(M, v) {
  const n = M.length, a = M.map((r, i) => [...r, v[i]]);
  for (let col = 0; col < n; col++) {
    let piv = col;
    for (let r = col + 1; r < n; r++) if (Math.abs(a[r][col]) > Math.abs(a[piv][col])) piv = r;
    [a[col], a[piv]] = [a[piv], a[col]];
    for (let r = 0; r < n; r++) if (r !== col) { const f = a[r][col] / a[col][col]; for (let k = col; k <= n; k++) a[r][k] -= f * a[col][k]; }
  }
  return a.map((r, i) => Math.round(r[n] / r[i] * 1e9) / 1e9);
}
console.log(solve([[2, 1, -1], [-3, -1, 2], [-2, 1, 2]], [8, -11, -3]));
const sieve = (n) => { const is = new Array(n + 1).fill(true); is[0] = is[1] = false; for (let i = 2; i * i <= n; i++) if (is[i]) for (let j = i * i; j <= n; j += i) is[j] = false; return is.reduce((ps, p, i) => p ? [...ps, i] : ps, []); };
console.log(sieve(60), sieve(10000).length);
const gcd = (a, b) => b === 0 ? a : gcd(b, a % b), lcm = (a, b) => a / gcd(a, b) * b;
console.log(gcd(1071, 462), [4, 6, 8].reduce(lcm), gcd(17, 5));
const xs = [2, 4, 4, 4, 5, 5, 7, 9];
const mean = xs.reduce((a, b) => a + b) / xs.length;
const sd = Math.sqrt(xs.reduce((s, x) => s + (x - mean) ** 2, 0) / xs.length);
const sorted = [...xs].sort((a, b) => a - b), median = (sorted[3] + sorted[4]) / 2;
console.log(mean, sd, median, Math.max(...xs) - Math.min(...xs));
const identity = (n) => Array.from({ length: n }, (_, i) => Array.from({ length: n }, (_, j) => +(i === j)));
console.log(JSON.stringify(mul(A, identity(3))) === JSON.stringify(A), identity(2));
let fibs = [0n, 1n]; while (fibs.length < 100) fibs.push(fibs[fibs.length - 1] + fibs[fibs.length - 2]);
console.log(fibs[99], fibs[99] % 1000000007n, (2n ** 128n).toString(16));
