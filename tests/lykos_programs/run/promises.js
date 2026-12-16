// Promise jobs, in the order ECMA-262 queues them.
const log = [];
const say = (s) => { log.push(s); console.log(s); };

Promise.resolve(1).then((v) => say("a" + v)).then(() => say("a2"));
new Promise((res) => { say("executor runs at once"); res(2); }).then((v) => say("b" + v));
queueMicrotask(() => say("microtask"));
setTimeout(() => say("timeout 0"), 0);
say("sync end");

const thenable = { then(onOk) { say("thenable.then called"); onOk("from thenable"); } };
Promise.resolve(thenable).then((v) => say(v));

Promise.reject(new Error("nope")).catch((e) => say("caught " + e.message)).finally(() => say("finally"));

const delayed = (v, ms) => new Promise((r) => setTimeout(() => r(v), ms));
// (Every timer started in one statement, their times far apart: a machine under load that stalls
// between two statements does not then fire a later one first.)
const [x, y, b, slow, fast] = [delayed("x", 160), delayed("y", 120), delayed("b", 40), delayed("slow", 240), delayed("fast", 80)];
Promise.all([x, y, "z"]).then((v) => say("all " + v.join(",")));
Promise.allSettled([Promise.reject(1), 2]).then((r) => say("allSettled " + JSON.stringify(r)));
Promise.any([Promise.reject(new Error("a")), b]).then((v) => say("any " + v));
Promise.any([Promise.reject(1), Promise.reject(2)]).catch((e) => say(e.constructor.name + " " + e.errors.join("+") + " " + e.message));
Promise.race([slow, fast]).then((v) => say("race " + v));

const { promise, resolve } = Promise.withResolvers();
promise.then((v) => say("withResolvers " + v));
resolve("ok");
Promise.try(() => { throw new RangeError("tried"); }).catch((e) => say("try " + e.name));

class Tracked extends Promise {
  static count = 0;
  constructor(ex) { super(ex); Tracked.count++; }
}
Tracked.resolve(5).then((v) => v * 2).then((v) => say("subclass " + v + " " + Tracked.count));

const p = new Promise((_, rej) => rej("handled in time"));
Promise.resolve().then(() => p.catch((v) => say("handled " + v)));
