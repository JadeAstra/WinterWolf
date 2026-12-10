// A small event simulation: a bank with tellers and a queue of customers, from a seeded generator.
let seed = 42;
const random = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
const customers = [];
let t = 0;
for (let i = 0; i < 25; i++) { t += Math.floor(random() * 4); customers.push({ id: i + 1, arrives: t, needs: 2 + Math.floor(random() * 6) }); }
function simulate(tellerCount) {
  const tellers = Array.from({ length: tellerCount }, (_, i) => ({ id: i + 1, freeAt: 0, served: 0 }));
  const waits = [];
  for (const c of customers) {
    const teller = tellers.reduce((best, x) => x.freeAt < best.freeAt ? x : best);
    const starts = Math.max(c.arrives, teller.freeAt);
    waits.push(starts - c.arrives);
    teller.freeAt = starts + c.needs;
    teller.served++;
  }
  const done = Math.max(...tellers.map(x => x.freeAt));
  return { tellerCount, average: +(waits.reduce((a, b) => a + b, 0) / waits.length).toFixed(2), longest: Math.max(...waits), done, served: tellers.map(x => x.served) };
}
for (const n of [1, 2, 3, 4]) console.log(simulate(n));
console.log(customers.slice(0, 5).map(c => `${c.id}@${c.arrives}+${c.needs}`).join(" "));
const histogram = {};
for (const c of customers) histogram[c.needs] = (histogram[c.needs] ?? "") + "*";
for (const [k, v] of Object.entries(histogram)) console.log(k.padStart(2), v);
