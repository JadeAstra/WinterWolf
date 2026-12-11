// Top-level await: its importers wait for it; a sync sibling runs first.
console.log("slow starts");
await null;
console.log("slow after one await");
export const value = await new Promise(resolve => setTimeout(() => resolve("slow value"), 5));
console.log("slow done");
