// A small text-processing program: word frequencies, line wrapping, a table, a caesar cipher, palindromes.
const text = `It was the best of times, it was the worst of times,
it was the age of wisdom, it was the age of foolishness,
it was the epoch of belief, it was the epoch of incredulity.`;
const words = text.toLowerCase().split(" ").join("\n").split("\n").map(w => w.replace(",", "").replace(".", "")).filter(w => w.length > 0);
const freq = {};
for (const w of words) freq[w] = (freq[w] || 0) + 1;
const top = Object.entries(freq).sort((x, y) => y[1] - x[1] || x[0].localeCompare(y[0])).slice(0, 6);
console.log(words.length, Object.keys(freq).length, top);
function wrap(s, width) {
  const lines = []; let line = "";
  for (const w of s.split(" ").join("\n").split("\n").filter(Boolean)) {
    if (line && (line + " " + w).length > width) { lines.push(line); line = w; } else line = line ? line + " " + w : w;
  }
  if (line) lines.push(line);
  return lines;
}
for (const l of wrap(text, 28)) console.log("|" + l.padEnd(28) + "|");
const rows = top.map(([w, n]) => [w, String(n), "#".repeat(n)]);
const widths = [0, 1, 2].map(i => Math.max(...rows.map(r => r[i].length)));
for (const r of rows) console.log(r.map((cell, i) => i === 1 ? cell.padStart(widths[i]) : cell.padEnd(widths[i])).join(" | "));
const caesar = (s, k) => [...s].map(ch => { const code = ch.charCodeAt(0); if (code >= 97 && code <= 122) return String.fromCharCode((code - 97 + k + 26) % 26 + 97); if (code >= 65 && code <= 90) return String.fromCharCode((code - 65 + k + 26) % 26 + 65); return ch; }).join("");
const secret = caesar("Hello, World!", 3);
console.log(secret, caesar(secret, -3));
const isPal = (s) => { const t = [...s.toLowerCase()].filter(ch => ch >= "a" && ch <= "z").join(""); return t === [...t].reverse().join(""); };
console.log(["A man, a plan, a canal: Panama", "racecar", "hello", ""].map(isPal));
const vowels = [...text].filter(ch => "aeiou".includes(ch.toLowerCase())).length;
console.log(vowels, text.split("\n").map(l => l.length));
