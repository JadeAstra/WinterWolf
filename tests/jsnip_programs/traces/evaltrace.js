// A trace through code made at run time.
function outer() {
  return eval("(function inner() { return new Error('from eval').stack; })()");
}
console.log(outer());
