// Conway's game of life on a small wrapping board, a few generations of a glider and a blinker.
const W = 10, H = 8;
const board = (cells) => { const b = Array.from({ length: H }, () => new Array(W).fill(0)); for (const [x, y] of cells) b[y][x] = 1; return b; };
const step = (b) => b.map((row, y) => row.map((alive, x) => {
  let n = 0;
  for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) if (dx || dy) n += b[(y + dy + H) % H][(x + dx + W) % W];
  return n === 3 || (alive && n === 2) ? 1 : 0;
}));
const show = (b) => b.map(r => r.map(c => c ? "#" : ".").join("")).join("\n");
let b = board([[1, 0], [2, 1], [0, 2], [1, 2], [2, 2], [7, 4], [7, 5], [7, 6]]);
for (let g = 0; g < 4; g++) { console.log(`generation ${g}, ${b.flat().reduce((a, c) => a + c)} alive`); console.log(show(b)); b = step(b); }
let c = b; for (let g = 0; g < 36; g++) c = step(c);
console.log(show(c) === show(b) ? "the glider came round" : "different", c.flat().filter(Boolean).length);
