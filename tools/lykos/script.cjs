// Runs a file as a classic script (as Lykos runs a .js), not as CommonJS: its top-level var and
// function are the global object's, its let and const the global scope's.
const vm = require("vm");
const fs = require("fs");
const f = process.argv[2];
vm.runInThisContext(fs.readFileSync(f, "utf8"), { filename: f });
