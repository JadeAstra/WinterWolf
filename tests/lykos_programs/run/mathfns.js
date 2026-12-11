// Math.
console.log(Math.abs(-3), Math.floor(-1.5), Math.ceil(-1.5), Math.trunc(-1.7), Math.sign(-3), Math.sqrt(2), Math.cbrt(27), Math.hypot(3, 4));
console.log(Math.pow(2, 0.5), Math.exp(1), Math.log(Math.E), Math.log2(8), Math.log10(1000), Math.log1p(0), Math.expm1(0));
console.log(Math.sin(Math.PI / 2), Math.cos(0), Math.tan(0), Math.atan2(1, 1), Math.asin(1), Math.acos(1), Math.atan(Infinity));
console.log(Math.min(3, 1, 2), Math.max(3, 1, 2), Math.min(), Math.max(NaN, 1), Math.round(1.5), Math.round(-1.5), Math.round(2.4999));
console.log(Math.fround(5.5), Math.fround(5.05), Math.clz32(1), Math.clz32(0), Math.imul(3, 4), Math.imul(0xffffffff, 5));
const r = Math.random();
console.log(r >= 0 && r < 1, typeof Math.PI, Math.SQRT2, Math.LN2, Object.keys(Math).length);
console.log(Math.sinh(1), Math.cosh(1), Math.tanh(1), Math.asinh(1), Math.acosh(1.25), Math.atanh(0.125));
// Node's last digit of some log1p-based results is one off (V8's are not correctly rounded; ww's are), so the values here are ones where both agree.;
console.log(Math.floor(5), Math.ceil(5.000001), Math.round(-0.4), Math.max(-0, 0), Math.min(0, -0));
