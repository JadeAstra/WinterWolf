// with (Annex B's part of the language, the JSnip plan's J8): names looked for on an object first.
var point = { x: 3, y: 4, len() { return Math.sqrt(this.x * this.x + this.y * this.y); } };
var x = "global x";
with (point) {
  console.log(x, y, len());          // the object's, and a method called on it
  x = 30;                            // sets the object's
  var made = x + y;                  // a var of the script's, its value from the object
}
console.log(x, point.x, made);

// Symbol.unscopables leaves names out; an array's keys, values and the rest are left out so.
var list = [1, 2, 3];
var values = "the script's values";
with (list) {
  console.log(length, typeof values, join("-"));
}

// Functions made inside keep the object.
function counter() {
  with ({ n: 0 }) {
    return function () { n += 1; return n; };
  }
}
var next = counter();
console.log(next(), next(), next());

// Compound assignment, ++ and ??= on the object's properties.
var o = { a: 1, b: null };
with (o) { a += 10; a++; b ??= "set"; }
console.log(o.a, o.b);

// typeof, delete, and names the object loses or gains.
var box = { item: "kept" };
with (box) {
  console.log(typeof item, typeof missing);
  delete item;
  console.log(typeof item);
}
var late = {};
var q = "outer q";
with (late) {
  late.q = "the object's q";
  console.log(q);
}

// eval inside sees the object; its var goes to the function, its value set on the object.
function evalInside() {
  var shown = [];
  with ({ v: 1 }) {
    shown.push(eval("v + 1"));
    eval("var v = 5");
    shown.push(v);
  }
  shown.push(typeof v);
  return shown.join(" ");
}
console.log(evalInside());

// A primitive is made an object; null is a TypeError.
with ("text") { console.log(length, charAt(1)); }
try { with (null) {} } catch (e) { console.log(e.name, e.message); }

// The completion value.
console.log(eval("1; with ({}) {}"), eval("2; with ({}) { 3 }"));
