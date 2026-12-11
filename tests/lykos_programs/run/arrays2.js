// More arrays: flat, flatMap, fill, copyWithin, find from the end, includes with NaN, sort stability, holes, length.
console.log([1, [2, [3, [4]]]].flat(), [1, [2, [3, [4]]]].flat(Infinity), [1, 2].flatMap(x => [x, x * 10]), [[1], [2]].flatMap(x => x));
console.log(new Array(4).fill(0), [1, 2, 3, 4, 5].fill(9, 1, 3), [1, 2, 3, 4, 5].copyWithin(0, 3), [1, 2, 3, 4, 5].copyWithin(-2, 0, 2));
console.log([5, 12, 8, 130].findLast(x => x > 10), [5, 12, 8, 130].findLastIndex(x => x > 200), [NaN].includes(NaN), [NaN].indexOf(NaN), [1, 2, 3].at(-1));
const people = [{ n: "a", age: 30 }, { n: "b", age: 25 }, { n: "c", age: 30 }, { n: "d", age: 25 }];
console.log(people.sort((x, y) => x.age - y.age).map(p => p.n).join(""), [10, 9, 1, 2].sort(), [10, 9, 1, 2].sort((a, b) => a - b), ["b", undefined, "a"].sort());
const holes = [1, , 3];
console.log(holes.length, 1 in holes, holes.map(x => x * 2), holes.forEach.length, Object.keys(holes), holes.indexOf(undefined), holes.includes(undefined), [...holes]);
const arr = [1, 2, 3];
arr.length = 1; console.log(arr); arr[4] = 5; console.log(arr, arr.length);
console.log(Array.from({ length: 3 }, (_, i) => i * i), Array.from("abc"), Array.of(7), Array.isArray(Array.prototype), [3, 1, 2].toSorted(), [1, 2, 3].toReversed(), [1, 2, 3].with(1, 9), [1, 2, 3, 4].toSpliced(1, 2));
console.log([1, 2, 3].reduce((a, b) => a + b), [[1, 2], [3]].reduce((a, b) => a.concat(b), []), [1, 2, 3].some(x => x > 2), [1, 2, 3].every(x => x > 0), [3, 4].entries().next().value, [...[7, 8].keys()]);
try { [].reduce((a, b) => a); } catch (e) { console.log(e.constructor.name, e.message); }
try { new Array(-1); } catch (e) { console.log(e.constructor.name, e.message); }
console.log([1, 2, 3].join(), [null, undefined, 1].join("-"), [[1, 2], [3]].toString(), String([1, [2, [3]]]), [1, 2, 3].lastIndexOf(3), [0, -0].indexOf(-0));
