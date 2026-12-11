console.log("quick runs");
Promise.resolve().then(() => console.log("quick's microtask"));
export const quick = "quick";
