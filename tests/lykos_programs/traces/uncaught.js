function g() { throw new TypeError("deep"); }
function h() { g(); }
h();
