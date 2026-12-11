// Date: time values, UTC's parts, the ISO and UTC strings, Date.parse in ECMA-262's format and the
// looser forms V8 takes, the setters, Annex B's getYear and setYear, how the console shows a date,
// and V8's messages. Written so that the local zone does not matter: a local time is shown by its
// parts, which are what was written whatever the zone.
function t(label, f) {
  try {
    const v = f();
    console.log(label, "=>", typeof v === "number" ? String(v) : v instanceof Date ? "Date " + v.getTime() : JSON.stringify(v));
  } catch (e) { console.log(label, "!!", e.name + ": " + e.message); }
}
function local(d) {
  return isNaN(d) ? "NaN" : [d.getFullYear(), d.getMonth() + 1, d.getDate(), d.getHours(), d.getMinutes(), d.getSeconds(), d.getMilliseconds(), d.getDay()].join(" ");
}
const ms = Date.UTC(2026, 11, 10, 21, 5, 9, 45);
const d = new Date(ms);
t("utc", () => ms);
t("lengths", () => [Date.length, Date.UTC.length, Date.parse.length, Date.name, Date.prototype.setHours.length, Date.prototype.setUTCFullYear.length, Date.prototype.setMonth.length, Date.prototype.setSeconds.length, Date.prototype.setMilliseconds.length, Date.prototype.setTime.length, Date.prototype.toJSON.length, Date.prototype[Symbol.toPrimitive].length, Date.prototype.setDate.length, Date.prototype.setFullYear.length]);
t("names", () => Object.getOwnPropertyNames(Date.prototype).filter(n => n !== "toTemporalInstant"));
t("ctor names", () => Object.getOwnPropertyNames(Date));
t("call", () => typeof Date(1, 2, 3));
t("toISOString", () => d.toISOString());
t("toUTCString", () => d.toUTCString());
t("toGMTString same", () => Date.prototype.toGMTString === Date.prototype.toUTCString);
t("toJSON", () => d.toJSON());
t("utc getters", () => [d.getUTCFullYear(), d.getUTCMonth(), d.getUTCDate(), d.getUTCDay(), d.getUTCHours(), d.getUTCMinutes(), d.getUTCSeconds(), d.getUTCMilliseconds(), d.getTime(), d.valueOf()]);
t("local ctor", () => local(new Date(2026, 11, 10, 25, 61, 61, 1001)));
t("local ctor 2 args", () => local(new Date(2026, 0)));
t("local ctor year 99", () => new Date(99, 0).getFullYear());
t("local ctor year 100", () => new Date(100, 0).getFullYear());
t("local round trip", () => { const x = new Date(2026, 5, 15, 12, 30); return [local(x), x.getTimezoneOffset() === -(Date.UTC(2026, 5, 15, 12, 30) - x.getTime()) / 60000]; });
t("utc year 5", () => Date.UTC(5, 0));
t("utc none", () => Date.UTC());
t("utc one", () => Date.UTC(2026));
t("utc nan", () => Date.UTC(2026, NaN));
t("utc frac", () => Date.UTC(2026.7, 1.9, 1.5, 1.2));
t("clip", () => [new Date(8.64e15).getTime(), new Date(8.64e15 + 1).getTime(), new Date(-8.64e15).getTime(), Object.is(new Date(-0.9).getTime(), -0), new Date(1.9).getTime()]);
t("min ISO", () => new Date(-8.64e15).toISOString());
t("max ISO", () => new Date(8.64e15).toISOString());
t("year 0 ISO", () => new Date(Date.UTC(0, 0, 1)).toISOString());
t("year -1 UTC", () => new Date(Date.UTC(-1, 0, 1)).toUTCString());
t("year 12345", () => [new Date(Date.UTC(12345, 0, 1)).toUTCString(), new Date(Date.UTC(12345, 0, 1)).toISOString()]);
t("years", () => [-5, 0, 1, 99, 10000, 275760].map(y => { const x = new Date(0); x.setUTCFullYear(y, 5, 15); return [x.toUTCString(), x.toISOString()]; }));
t("invalid", () => [String(new Date(NaN)), new Date(NaN).toDateString(), new Date(NaN).toTimeString(), new Date(NaN).toUTCString(), new Date(NaN).toJSON(), new Date(NaN).getDay(), new Date(NaN).toLocaleString(), new Date(NaN).getTimezoneOffset()]);
t("invalid ISO", () => new Date(NaN).toISOString());
t("not date", () => Date.prototype.getTime.call({}));
t("not date 2", () => Date.prototype.toString.call(1));
t("not date 3", () => Date.prototype.setHours.call({}, 1));
t("not date 4", () => Date.prototype.getYear.call({}));
t("not date 5", () => Date.prototype.toGMTString.call({}));
t("toPrimitive", () => [d[Symbol.toPrimitive]("number"), d[Symbol.toPrimitive]("default") === d.toString(), d[Symbol.toPrimitive]("string") === String(d)]);
t("toPrimitive bad", () => d[Symbol.toPrimitive]("x"));
t("toPrimitive this", () => Date.prototype[Symbol.toPrimitive].call(1, "number"));
t("toPrimitive generic", () => Date.prototype[Symbol.toPrimitive].call({ valueOf() { return 5; }, toString() { return "s"; } }, "default"));
t("toPrimitive desc", () => [Object.getOwnPropertyDescriptor(Date.prototype, Symbol.toPrimitive).writable, Date.prototype[Symbol.toPrimitive].name]);
t("plus", () => [typeof (d + 1), d - 0, d == d.toString(), new Date(1) < new Date(2)]);
t("toJSON generic", () => Date.prototype.toJSON.call({ toISOString() { return "x"; } }));
t("toJSON inf", () => Date.prototype.toJSON.call({ valueOf() { return Infinity; }, toISOString() { return "x"; } }));
t("toJSON no iso", () => Date.prototype.toJSON.call({}));
t("JSON", () => JSON.stringify({ d }));
t("new from date", () => new Date(d).getTime());
t("new from string obj", () => new Date(new String("2026-01-01")).getTime());
t("new valueOf", () => new Date({ valueOf() { return 1234; } }).getTime());
t("new toPrimitive string", () => new Date({ [Symbol.toPrimitive]() { return "2026-01-01T00:00:00Z"; } }).getTime());
t("utc setters", () => {
  const x = new Date(ms);
  return [x.setUTCMilliseconds(5), x.setUTCSeconds(70), x.setUTCMinutes(1, 2, 3), x.setUTCHours(-1), x.setUTCDate(0), x.setUTCMonth(13, 5), x.setUTCFullYear(2020, 1, 29), x.setTime(5), x.setUTCHours(30), x.setUTCFullYear(1999)];
});
t("local setters", () => {
  const x = new Date(2026, 0, 31, 12);
  const out = [];
  x.setMonth(1); out.push(local(x));
  x.setDate(0); out.push(local(x));
  x.setHours(-1, 30); out.push(local(x));
  x.setFullYear(2020, 1, 29); out.push(local(x));
  x.setMinutes(90, 61, 1001); out.push(local(x));
  x.setMilliseconds(-1); out.push(local(x));
  return out;
});
t("set on NaN", () => { const x = new Date(NaN); return [x.setHours(1), x.setUTCHours(1), x.setUTCFullYear(2026), x.getTime(), local((x.setTime(NaN), x.setFullYear(2026), x))]; });
t("set NaN arg", () => { const x = new Date(ms); return [x.setMinutes(NaN), x.getTime()]; });
t("set order", () => {
  const log = [];
  const x = new Date(NaN);
  x.setHours({ valueOf() { log.push("h"); return 1; } }, { valueOf() { log.push("m"); return 1; } });
  return log;
});
t("set no arg", () => new Date(ms).setHours());
t("year", () => { const x = new Date(2026, 5, 1); return [x.getYear(), typeof x.setYear(98), local(x), (x.setYear(2001), local(x)), x.setYear(NaN), x.getTime(), local((x.setYear(5), x))]; });
t("now", () => [typeof Date.now(), Math.abs(Date.now() - new Date().getTime()) < 10000]);
t("parse iso", () => ["2026", "2026-12", "2026-12-10", "2026-12-10T10:00Z", "2026-12-10T10:00:00.123Z", "2026-12-10T10:00:00.1Z", "2026-12-10T10:00:00.123456Z", "+002026-12-10", "-000001-01-01T00:00:00Z", "-000000-01-01T00:00:00Z", "2026-12-10T24:00:01", "2026-02-30", "2026-13-01", "2026-12-10T10:00+05:30", "2026-12-10T10:00:00+0530", "2026-12-10T10:00:60Z", "2026-12-10t10:00z", "2026-12-10T10Z", "2026-01-01T10:00:00+05", "1970-01-01T00:00:00.000+24:00", "1970-01-01T00:00:00.000+23:59", "2026-01-01T10:00:00-00:00", "2026-01-01T10:00:00ZZ", "2026-01-01T00:00:00Z ", "2026-01-01T10:00:00.Z"].map(s => [s, Date.parse(s)]));
t("parse iso local", () => ["2026-12-10T10:00", "2026-12-10T24:00", "2026-12-10T10:00:00.5"].map(s => [s, local(new Date(s))]));
t("parse zoned", () => ["Thu, 10 Dec 2026 21:05:09 GMT", "Dec 10, 2026 22:05:09 UTC", "Thu, 10 Dec 2026 15:00:00 GMT+0100", "Sat, 01 Jan 2000 00:00:00 PST", "Jan 1, 2000 EDT", "Mon Jan 1 2000 00:00:00 GMT+0100 (CET)", "1 January 2000 00:00:00 UTC+1", "Thu Dec 10 2026 21:05:09 GMT-0500 (Eastern Standard Time)", "Jan 1 2026 10:00 GMT+5", "Jan 1 2026 10:00 GMT+530", "Jan 1 2026 10:00 GMT+05:30", "Jan 1 2026 10:00 +0530", "Jan 1 2026 10:00 -5", "Jan 1 2026 10:00 Z", "Jan 1 2026 10:00 UT", "Jan 1 2026 10:00 CST", "Jan 1 2026 10:00 MDT", "Jan 1 2026 10:00 (comment) GMT", "Jan 1 2026 10:00 GMT+5 EST", "Jan 1 2026 10:00 EST+1", "Jan 1 2026 10:00 UTC-0:30", "Jan 1 2026 10:00 GMT+24", "Jan 1 2026 10:00 GMT+9999", "Jan 1 2026 10:00 +50", "Jan 1 2026 10:00 +5000", "Jan 1 2026 10:00 +05000", "Jan 1 2026 10:00 GMT-0100 GMT+0100", "Jan 1 2026 GMT", "Jan 1 2026 z", "2026-12-10 10:00Z", "1 Jan 2026 10:00:00 UT+01:00", "Jan 1 2026 10:00:00 GMT+0100 (CET) extra", "Sat Sep 13 275760 00:00:00 GMT", "Sat Sep 13 275760 00:00:01 GMT", "Tue Apr 20 -271821 00:00:00 GMT", "Jan 1 2026 10:00 +", "Jan 1 2026 10:00 - 0500"].map(s => [s, Date.parse(s)]));
t("parse loose", () => ["Dec 10 2026", "December 10, 2026 10:00 PM", "12/10/2026", "2026/12/10", "10 Dec 2026", "2026-12-10 10:00", "2026-12-1", "1/2/3", "garbage", "", "12345", "Jan 1 2026 10:00 am", "Jan 1 2026 12:00 am", "2026-12-10T10:00:00 GMT", "Jan 32 2000", "Feb 29 2001", "  Jan 1 2000  ", "Jan-1-2000", "2000 Jan 1", "Jan 1 2000 1:2:3", "Jan 1 2000 13:00 PM", "6/2026",
  "foo 2026 Jan 1", "Jan 1 2026 foo", "Dec 10", "Dec 2026", "10 2026", "Jan 1 50", "Jan 1 49", "Jan 1 0049", "Jan 1 100", "1/2/49", "1/2/50", "2026-1-2", "1-2-2026", "2-1", "13/1/2026", "1/13/2026", "32/1/2026", "2026 1 2", "1 2 2026", "Jan 2026 1", "1 2026 Jan",
  "Jan 1 2026 10:00:00.5", "Jan 1 2026 10:00:00.123456", "Jan 1 2026 10.00", "Jan 1 2026 10:00 XYZ", "Jan 1 2026 (x (nested)) 10:00", "Jan 1 2026 24:00", "Jan 1 2026 24:01", "Jan 1 2026 23:60", "Jan 1 2026 12 PM", "Jan 1 2026 PM 3:00", "Jan 1 2026 3:00 P.M.",
  "January 1 2026", "Janu 1 2026", "Ja 1 2026", "Janxyz 1 2026", "Sept 1 2026", "Thursday Jan 1 2026", "Th Jan 1 2026", "Jan 1 2026 Thu", "2026-01-01T", "2026-01-01 T10:00", "2026-01-01  10:00", "2026-01 10:00", "+0020260-01-01", "002026-01-01",
  "10:00 Jan 1 2026", "10:00", "Jan 1 2026 10", "Jan 1 2026 10 20", "Jan 1, 2026, 10:00", "Jan. 1, 2026", "1.2.2026", "2026.1.2", "Jan 1 -2026", "-2026 Jan 1", "Jan 1 275760", "Jan 1 275761", "Jan 1 - 2026", "1/-2/2026", "Jan 1 2026 -0500",
  "-1 Jan 2026", "Jan -1 2026", "Jan 001 2026", "Jan 0 2026", "Jan", "5", "32", "0", "1 2 3 4", "Jan 2026 2027", "Jan 1 2026 10:00 10:00", "Jan 1 2026 am", "Jan 1 2026 10:00 am pm", "Jan 1 2026 10: 00", "Jan 1 2026 10:", "Jan 1 2026 10:00:00.", "Jan 1 2026 10:00.5", "Jan 1 2026 10:00:00:00",
  "Jan 1 2026 1:2:3.4567", "Jan 1 2026 0:00 am", "Jan 1 2026 12:30 pm", "Jan 1 2026 00:30 pm", "Jan Feb 1 2026", "1 2026 2", "Jan 1 2026 )", "(Jan 1 2026)", "Jan 1 2026 10:00 (unclosed", "GMT Jan 1 2026", "PST 1/2/2026 10:00", "Jan1 2026", "1Jan2026", "Jan 1 2026 10am", "2026-W01", "2026-001", "Jan 1 2026 1e3", "20260-01-01", "-0001-01-01"].map(s => [s, local(new Date(s))]));
console.log(d);
console.log([d, new Date(NaN)]);
console.log({ d, e: new Date(NaN) });
class Sub extends Date { foo() { return 1; } }
const sub = new Sub(0);
console.log(sub, sub.foo(), Object.prototype.toString.call(sub), [sub]);
const own = new Date(0); own.foo = 1; console.log(own, { own });
const bad = new Date(NaN); bad.bar = 2; console.log(bad);
console.log(Object.create(Date.prototype));
t("tag", () => [Object.prototype.toString.call(d), Object.prototype.toString.call(Date.prototype)]);
t("proto getTime", () => Date.prototype.getTime());
t("construct object", () => Object.prototype.toString.call(Reflect.construct(Date, [0], Object)));
