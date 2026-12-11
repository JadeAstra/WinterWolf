// The remainder operator in a module (the JSnip plan, J5: found running real scripts).
import gcd, { odd, where } from "./_modules/remainder.mjs";
console.log(gcd(12, 18), gcd(17, 5), odd(3), odd(10), where);
console.log(7 % 3, -7 % 3, 7.5 % 2, import.meta.url.endsWith("module_remainder.mjs"));
