// Conversions: == against ===, + with strings and objects, ToNumber of strings, truthiness, comparisons.
console.log(1 == "1", 0 == "", null == undefined, null == 0, undefined == 0, NaN == NaN, [] == false, [0] == false, "0" == false, [1, 2] == "1,2", {} == "[object Object]");
console.log(1 + "2", "3" - 1, "3" * "4", true + 1, null + 1, undefined + 1, [] + [], [] + {}, ({}) + "", [1] + [2], 1 + null + "x");
console.log(Number(""), Number(" 12 "), Number("1e3"), Number("0x10"), Number("0b11"), Number("12px"), Number(null), Number(undefined), Number([]), Number([5]), Number([1, 2]), Number(true), Number("-0"), +"Infinity");
console.log(!!"", !!"0", !!0, !!-0, !!NaN, !!null, !!{}, !![], !!0n, !!1n, !!Symbol());
console.log("b" > "a", "B" > "a", "10" < "9", 10 < 9, "10" < 9, null >= 0, null > 0, undefined >= 0, NaN <= NaN, [2] > 1, "abc" < "abd");
console.log(String(123), String(-0), String(1e21), String(1e-7), String(123e-20), String([1, [2, 3]]), String({}), String(null), String(Symbol("d")), `${[]}`);
console.log(parseInt("42px"), parseInt("  -0x1A"), parseInt("101", 2), parseInt("z", 36), parseInt(""), parseFloat("3.14abc"), parseFloat(".5e1"), parseInt(0.0000005), parseInt("1e3"));
console.log(typeof NaN, typeof null, typeof [], typeof function () {}, typeof class {}, typeof Symbol(), typeof 1n, typeof undefined);
const v = { valueOf() { return 10; }, toString() { return "obj"; } };
console.log(v + 1, `${v}`, v * 2, v > 9, String(v), v + "", JSON.stringify({ v }), [v] + "");
console.log(1 < 2 < 3, 3 > 2 > 1, "5" + 3 - 2, "5" - 3 + 2, 0.1 * 3, 9007199254740993, -0 === 0, Object.is(-0, 0), 1 / -0);
