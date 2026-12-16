// A listener's error (J7): the other listeners run and dispatchEvent returns; the error is
// uncaught once the code that dispatched has run, and ends the program.
const t = new EventTarget();
t.addEventListener("boom", () => { throw new Error("in listener"); });
t.addEventListener("boom", () => console.log("second still runs"));
console.log("dispatch returns", t.dispatchEvent(new Event("boom")));
console.log("after the dispatch");
setTimeout(() => console.log("never"), 10);
