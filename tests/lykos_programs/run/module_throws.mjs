// An error a module's top level throws: what ran before it printed, then exit code 1.
import { quick } from "./_modules/quick.mjs";
console.log("main runs", quick);
null.property;
