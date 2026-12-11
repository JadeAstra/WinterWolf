// A JSnip module importing WinterWolf: a library by its name (ww:Crypto), a file by its path
// (./geo.ww); tests/jsnip_ww_imports.ww runs it.
import { Sha256 } from "ww:Crypto";
import { scale, hello, Point, Units, corners } from "./geo.ww";

// Values crossing: a Uint8Array as Bytes, Bytes back as a Uint8Array; whole numbers given for
// floats; a list back as an array.
const digest = Sha256.hash(new TextEncoder().encode("abc"));
console.log(digest instanceof Uint8Array, digest.length, digest[0].toString(16));
console.log(scale(2, 3), scale(1.5, 2), hello(), hello("JSnip"), scale.length, scale.name);
const p = new Point(3, 4);
console.log(p.length(), p.x, Point.origin().y, Units.km(2500), typeof Point, p instanceof Point);
const cs = corners(2);
console.log(Array.isArray(cs), cs.length, cs.map(c => c.x + "," + c.y).join(" "), cs[1] instanceof Point);
try { scale("a", 1) } catch (e) { console.log(e.name, e.message) }
try { new Point(1) } catch (e) { console.log(e.name, e.message) }
export const area = p.x * p.y;
