// An import no module exports: a SyntaxError as the modules are linked, before any of them runs.
import { fromMore, notExported } from "./_modules/more.mjs";
console.log("never printed", fromMore, notExported);
