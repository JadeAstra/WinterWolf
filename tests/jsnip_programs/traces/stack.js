function f(){ return new Error("x").stack }
console.log(f())
