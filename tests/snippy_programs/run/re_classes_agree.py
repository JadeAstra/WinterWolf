# re's \w, \d and \s (and their opposites, with and without IGNORECASE) agree with str's methods
# at each code point: what each finds is what str.isalnum or "_", str.isdecimal and str.isspace
# say. Each count of disagreements is 0 whatever Unicode version the two share. Planes 0 to 3
# and 14 hold every character Unicode 17 gives a class (the rest are private use or unassigned).
import re

text = "".join(chr(c) for c in list(range(0x40000)) + list(range(0xE0000, 0xE1000)) if not 0xD800 <= c <= 0xDFFF)
classes = {
    r"\w": lambda ch: ch.isalnum() or ch == "_",
    r"\d": str.isdecimal,
    r"\s": str.isspace,
}
for pattern, test in classes.items():
    want = {ch for ch in text if test(ch)}
    for flags in (0, re.IGNORECASE):
        found = set(re.findall(pattern, text, flags))
        other = set(re.findall(pattern.upper(), text, flags))
        print(pattern, flags, len(found ^ want), len(other & want), len(found | other) == len(text))
words = re.findall(r"\w+", "naïve café Ⅻ ٣٤ x_y 𝔘𝔫𝔦")
print(words)
print(re.fullmatch("(?P<\u00e9t\u00e9>a)", "a").groupdict())
try:
    re.compile(r"(?P<1a>x)")
except re.error as e:
    print("re.error", e)
