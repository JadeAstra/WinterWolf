// A trace through a class's constructor and method, an arrow, and a callback.
class Account {
  constructor(owner) { this.owner = owner; }
  withdraw(amount) {
    const check = (n) => {
      if (n > 10) throw new RangeError("too much: " + n);
    };
    [amount].forEach(check);
  }
}
function run() {
  try {
    new Account("ann").withdraw(50);
  } catch (e) {
    console.log(e.stack);
  }
}
run();
