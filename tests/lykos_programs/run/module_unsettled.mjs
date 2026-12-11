// A top-level await that nothing will ever settle: Node's exit code 13.
console.log("waiting forever");
await new Promise(() => {});
console.log("never printed");
