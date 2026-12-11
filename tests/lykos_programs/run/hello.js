function add(a, b) {
  return a + b;
}
let total = 0;
for (let i = 0; i < 10; i++) {
  total = add(total, i);
}
const o = { x: total, y: [1, 2.5, "s"], z: null };
console.log("total", total, o);
console.log(`t=${total * 2}`);
