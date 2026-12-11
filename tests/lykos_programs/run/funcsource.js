// Function.prototype.toString: a function's own text for the script's, "[native code]" for built-ins.
function plain(a, /* comment kept */ b) {
  return a + b; // and this
}
const arrow = async => async * 2, gen = function* named() { yield 1; };
class Shape extends Object {
  static   create() { return new Shape(); }
  get area() { return 0; }
  #hidden() {}
  ["computed" + "Name"](x) { return x; }
}
const lit = { method() {}, get g() { return 1; }, set s(v) {}, *gm() {}, "quoted key"() {}, 42() {} };
console.log(plain.toString());
console.log(String(arrow), "" + gen, `${Shape}`);
console.log(Shape.create.toString(), Object.getOwnPropertyDescriptor(Shape.prototype, "area").get.toString(), Shape.prototype.computedName.toString());
console.log(Object.values(Object.getOwnPropertyDescriptors(lit)).map(d => String(d.value || d.get || d.set)).join(" | "));
console.log(Math.max.toString(), parseInt.toString(), Array.prototype.push.toString(), plain.bind(null).toString(), Symbol.toString());
console.log(new Function("a", "b", "return a + b").toString());
console.log(new Function().toString(), eval("(function fromEval() { return 1 })").toString(), eval("() => 2").toString());
console.log((function () {}).toString(), (() => {}).toString(), (class {}).toString(), (class Named { }).toString());
