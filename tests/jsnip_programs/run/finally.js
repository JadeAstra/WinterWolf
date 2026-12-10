// try, catch and finally: order, return overriding, nested, rethrow, finally after break and continue.
const log = [];
function f1() { try { log.push("try"); return "from try"; } finally { log.push("finally"); } }
console.log(f1(), log.join(","));
function f2() { try { return 1; } finally { return 2; } }
function f3() { try { throw new Error("x"); } catch (e) { return "caught " + e.message; } finally { log.push("f3 finally"); } }
function f4() { try { throw 1; } finally { return "finally swallows"; } }
console.log(f2(), f3(), f4());
function f5() { for (let i = 0; i < 3; i++) { try { if (i === 1) continue; if (i === 2) break; log.push("body " + i); } finally { log.push("fin " + i); } } return log.slice(-4); }
console.log(f5());
function f6() { try { try { throw new TypeError("inner"); } finally { log.push("inner finally"); } } catch (e) { return e.name + " outer caught"; } }
console.log(f6(), log[log.length - 1]);
function f7() { let i = 0; try { return i; } finally { i = 10; } }
console.log(f7());
try { try { throw new Error("first"); } catch (e) { throw new Error("second", { cause: e }); } } catch (e) { console.log(e.message, e.cause.message); }
try { null.x; } catch ({ name, message }) { console.log(name, message); }
try { throw { code: 42 }; } catch { console.log("binding-less catch"); }
const g = (function* () { try { yield 1; yield 2; } finally { log.push("gen finally"); } })();
g.next(); g.return(); console.log(log[log.length - 1]);
label: try { break label; } finally { console.log("finally on break"); }
console.log((() => { try { return "a"; } catch { return "b"; } finally { console.log("before return"); } })());
