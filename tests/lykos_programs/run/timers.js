// Timers: their order by delay, intervals, clearing and arguments. Each stage is started by the
// one before, so that the order is the same however long a busy machine keeps a timer waiting:
// timers set at one moment run in the order of their delays, overdue or not.
const cancelled = setTimeout(() => console.log("never runs"), 1);
clearTimeout(cancelled);
let n = 0;
const iv = setInterval(() => {
  n++;
  console.log("interval", n);
  if (n === 3) {
    clearInterval(iv);
    setTimeout(() => console.log("after interval"), 1);
    setTimeout(() => console.log("at 40"), 40);
    setTimeout(() => {
      console.log("at 60");
      setTimeout(nested, 5);
    }, 60);
    setTimeout((a, b) => console.log("args", a, b), 25, "x", 42);
  }
}, 2);
function nested() {
  console.log("nested outer");
  Promise.resolve().then(() => console.log("nested microtask"));
  setTimeout(() => {
    console.log("nested inner");
    setTimeout(() => console.log("timeout after the immediate"), 0);
    setImmediate((v) => console.log("immediate", v), "arg");
  }, 0);
}
Promise.resolve().then(() => console.log("promise first"));
console.log(typeof cancelled, typeof iv.ref, typeof +iv);
try { setTimeout("code"); } catch (e) { console.log(e.name, e.code); }
