// Functions declared in blocks, in sloppy code (Annex B.3.3, the Lykos plan's J8): a var of the
// function's as well, given the function as the declaration is reached.
function inFunction() {
  var seen = [typeof inner];
  {
    seen.push(typeof inner);
    function inner() { return "inner"; }
  }
  seen.push(typeof inner, inner());
  return seen.join(" ");
}
console.log(inFunction());

// An if's branch.
function branch(flag) {
  if (flag) function chosen() { return "yes"; } else function chosen() { return "no"; }
  return chosen();
}
console.log(branch(true), branch(false));

// Not where a let of the name is around it, nor for a parameter of the name.
function blocked(param) {
  let kept = "let";
  { function kept() {} }
  { function param() {} }
  return typeof kept + " " + typeof param;
}
console.log(blocked(5));

// A function of the name already: the block's replaces it as reached.
function replaced() {
  var before = f();
  { function f() { return "block"; } }
  function f() { return "top"; }
  return before + " " + f();
}
console.log(replaced());

// switch cases, and the script's own top level.
switch (2) { case 2: function fromSwitch() { return "switch"; } }
console.log(fromSwitch());
console.log(typeof topBlock);
{ function topBlock() {} }
console.log(typeof topBlock);

// eval code, direct and indirect.
function viaEval() {
  eval("{ function madeByEval() { return 'eval'; } }");
  return madeByEval();
}
console.log(viaEval());
(0, eval)("{ function madeGlobally() {} }");
console.log(typeof madeGlobally);

// Strict code keeps them in their blocks.
(function () {
  "use strict";
  { function strictOnly() {} }
  console.log(typeof strictOnly);
})();

// escape and unescape (B.2.1), and a call as an assignment's target (a ReferenceError as it runs).
console.log(escape("a b+c/ä€"), unescape("%u20AC%41%zz"));
function call() { return {}; }
try { call() = 1; } catch (e) { console.log(e.name, e.message); }
for (var initialized = "first" in {}) {}
console.log(initialized);
