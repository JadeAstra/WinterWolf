// Number formatting and parsing: toFixed, toPrecision, toExponential, toString with radix, Number's statics.
const xs = [0, -0, 1, 1.005, 123.456, 1e21, 1e-7, 0.000001234, -42.5, 255, 2 ** 53, NaN, Infinity];
for (const x of xs) console.log(x, x.toFixed(2), x.toPrecision(4), x.toExponential(3), Number.isFinite(x) && Number.isInteger(x) ? x.toString(16) : "-");
console.log((255).toString(2), (255).toString(36), (-255).toString(16), (0.5).toString(2), (3.75).toString(16), (1e21).toString(36).length > 0);
console.log(Number.isInteger(5.0), Number.isInteger("5"), Number.isSafeInteger(2 ** 53), Number.isNaN("x"), isNaN("x"), Number.parseFloat === parseFloat, Number.EPSILON > 0, Number.MIN_VALUE, Number.MAX_VALUE);
console.log((1234.5678).toFixed(0), (0.5).toFixed(0), (1.5).toFixed(0), (2.5).toFixed(0), (1.45).toFixed(1), (8.345).toFixed(2), (1e-10).toFixed(3), (123).toPrecision(2), (0.00001).toPrecision(1));
console.log(1 / 3, 2 / 3, 10 / 3, 1e300 * 1e10, -1e300 * 1e10, 5e-324, 5e-324 / 2, 0.1 * 0.2, 123456789012345680000, 1.7976931348623157e308);
console.log(Number("  0b101  "), Number("1_000"), Number(".5"), Number("5."), Number("+.5e-1"), Number("--1"));
try { (1).toFixed(101); } catch (e) { console.log(e.constructor.name, e.message); }
try { (1).toString(1); } catch (e) { console.log(e.constructor.name, e.message); }
