// A job scheduler: at most `limit` jobs at once, retries with back-off, results in order.
class Scheduler {
  #limit; #running = 0; #queue = []; #log = [];
  constructor(limit) { this.#limit = limit; }
  get log() { return this.#log; }
  run(name, job, retries = 0) {
    return new Promise((resolve, reject) => {
      this.#queue.push({ name, job, retries, resolve, reject, attempt: 0 });
      this.#pump();
    });
  }
  #pump() {
    while (this.#running < this.#limit && this.#queue.length > 0) {
      const task = this.#queue.shift();
      this.#start(task);
    }
  }
  async #start(task) {
    this.#running++;
    this.#log.push(`start ${task.name}#${task.attempt}`);
    try {
      const v = await task.job(task.attempt);
      this.#log.push(`done ${task.name}`);
      task.resolve(v);
    } catch (e) {
      if (task.attempt < task.retries) {
        task.attempt++;
        this.#log.push(`retry ${task.name}: ${e.message}`);
        await new Promise((r) => setTimeout(r, task.attempt * 2));
        this.#queue.unshift(task);
      } else {
        this.#log.push(`failed ${task.name}`);
        task.reject(e);
      }
    } finally {
      this.#running--;
      this.#pump();
    }
  }
}

const wait = (ms) => new Promise((r) => setTimeout(r, ms));
const s = new Scheduler(2);
const jobs = [
  s.run("a", async () => { await wait(30); return "A"; }),
  s.run("b", async () => { await wait(10); return "B"; }),
  s.run("flaky", async (attempt) => { await wait(5); if (attempt < 2) throw new Error("try " + attempt); return "F"; }, 3),
  s.run("doomed", async () => { throw new Error("always"); }, 1),
  s.run("c", () => "C (not async)"),
];
Promise.allSettled(jobs).then((results) => {
  for (const r of results) console.log(r.status, r.value ?? r.reason.message);
  // (The retries are sorted: when each happens depends on how busy the machine is.)
  console.log(s.log.length > 8, s.log.filter((l) => l.startsWith("retry")).sort().join("; "));
  console.log(s.log.filter((l) => l.startsWith("done")).length);
});
