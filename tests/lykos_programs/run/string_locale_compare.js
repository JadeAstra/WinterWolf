// localeCompare: CLDR's root collation order, as Node's ICU gives it for en-US (which keeps the root order).
// (No code point from U+10F800: ww keeps lone surrogates there.)
const words = ["b", "A", "a", "B", "é", "e", "E", "É", "ë", "f", "résumé", "Resume", "resume", "Résumé", "co-op", "coop", "co op",
  "Ö", "ö", "ö", "Z", "z", "ß", "ss", "SS", "æ", "ae", "Æ", "10", "9", "1", "01", "①", "½", "½x", "", " ", "\t", "_", "-", "!", "?",
  "a\u0000b", "ab", "a­b", "中", "国", "亜", "한국", "한", "日本", "にほん", "ニホン", "ｎ", "Ｎ", "ﬁ", "fi", "ǆ", "dž", "Dž", "ŉ", "ʼn",
  "Ω", "ω", "Ω", "α", "Α", "ά", "ἀ", "я", "Я", "ё", "е", "א", "ب", "ا", "अ", "क", "क्ष", "ก", "เก", "ᄀ", "😀", "😁", "👍🏽", "👍",
  "�", "￿", "￾", "\u{E0001}", "\u{1D400}", "Ạ́", "Ạ́", "Ạ́", "ḁ", "ɑ", "ꞵ", "ŀ", "l·", "l·"];
const sorted = [...words].sort((x, y) => x.localeCompare(y) || (x < y ? -1 : x > y ? 1 : 0));
console.log(JSON.stringify(sorted));
const pairs = [];
for (let i = 0; i < words.length; i += 7) for (let j = 0; j < words.length; j += 5) pairs.push(Math.sign(words[i].localeCompare(words[j])));
console.log(pairs.join(""));
console.log("a".localeCompare("b"), "b".localeCompare("a"), "a".localeCompare("a"), "ö".localeCompare("ö"), "\uD800".localeCompare("\uDC00"), "\uD800".localeCompare("a"));
