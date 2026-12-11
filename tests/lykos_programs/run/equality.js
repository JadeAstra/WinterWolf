// Equality, typeof, truthiness.
const values = [0, -0, 1, "", "0", "1", "a", null, undefined, NaN, true, false, [], [0], {}, 0n];
for (const v of values) {
  console.log(typeof v, !!v, v == 0, v == "", v == null, v === v, Object.is(v, -0));
}
console.log(null == undefined, null === undefined, NaN == NaN, [1] == 1, [1, 2] == "1,2", ({}) == "[object Object]");
console.log("1" == 1, true == 1, true == "1", false == "", false == [], null == 0, undefined == 0, 1n == 1, 1n == "1");
console.log(typeof undefined, typeof null, typeof {}, typeof [], typeof function () {}, typeof (() => 1), typeof Symbol(), typeof undeclaredName);
const o = {}; const p = o;
console.log(o === p, o === {}, [] === [], "a" === "a");
console.log(1 < 2 < 3, 3 > 2 > 1, null >= 0, undefined >= 0, "a" < 1, [2] > 1, NaN < 1, NaN >= 1);
