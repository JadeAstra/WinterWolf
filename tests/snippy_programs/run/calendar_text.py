# TextCalendar as CPython 3.14 lays it out: formatmonth and formatyear over many years, months and
# first weekdays, with w, l, c and m (small, large, below their least, of the wrong kind), prmonth
# and pryear, the module's month and calendar, each format* method alone, a subclass's own
# formatday and formatweekday used, and LocaleTextCalendar with the C locale.
import calendar
import random

def t(label, f):
    try:
        r = f()
        print(label, repr(r))
    except Exception as e:
        print(label, type(e).__name__, e)

rng = random.Random(5)
for i in range(30):
    year = rng.choice([1, 2, 99, 1900, 1999, 2000, 2023, 2024, 2100, 9999, rng.randint(1, 9999)])
    month = rng.randint(1, 12)
    fw = rng.randint(0, 6)
    w = rng.choice([0, 1, 2, 3, 4])
    l = rng.choice([0, 1, 2])
    print(f"== {year} {month} fw={fw} w={w} l={l}")
    print(calendar.TextCalendar(fw).formatmonth(year, month, w, l), end="")
for year, fw, w, l, c, m in [(2024, 0, 2, 1, 6, 3), (2023, 6, 2, 1, 6, 3), (1, 0, 2, 1, 6, 3), (9999, 3, 2, 1, 6, 3),
                             (2024, 1, 3, 1, 2, 4), (2025, 6, 1, 0, 0, 6), (2000, 2, 2, 1, 6, 12), (1999, 5, 2, 2, 3, 1),
                             (2026, 4, 4, 1, 1, 2), (2024, 0, 2, 1, 6, 5), (2024, 0, 2, 1, 6, 7), (2024, 0, 2, 1, 6, 13)]:
    print(f"== year {year} fw={fw} w={w} l={l} c={c} m={m}")
    print(calendar.TextCalendar(fw).formatyear(year, w, l, c, m), end="")
tc = calendar.TextCalendar()
print(repr(tc.formatyear(2024, m=-1)), repr(tc.formatyear(2024, 2, 1, 6, -5)))
print(repr(tc.formatyear(2024, w=2, l=1, c=6, m=2)[:200]))
calendar.prmonth(2024, 2)
calendar.prmonth(2024, 3, 3, 2)
calendar.prcal(2023)
calendar.prcal(2022, 1, 1, 2, 4)
tc.prmonth(2021, 7, l=2)
tc.pryear(2020, m=6)
tc.prweek([(1, 0), (2, 1), (0, 2)], 3)
print("|")
print(calendar.month(2024, 7), end="")
print(calendar.month(2024, 7, 4, 2), end="")
print(calendar.calendar(2019, 3, 1, 4, 2), end="")
print(calendar.calendar(2019), end="")

# ---- each method alone ----
for day, wd, width in [(0, 0, 2), (5, 0, 2), (15, 3, 2), (5, 0, 1), (15, 0, 6), (100, 0, 1), (-3, 0, 4), (7, 0, 0),
                       (0, 0, 0), (31, 6, 5), (True, 0, 3), (5.0, 0, 3), ("x", 0, 4), (None, 0, 2), (5, 0, 2.0)]:
    t(f"formatday{(day, wd, width)}", lambda: tc.formatday(day, wd, width))
for day, width in [(0, 1), (0, 2), (0, 3), (0, 8), (0, 9), (0, 20), (6, 3), (-1, 3), (7, 3), (3, 0), (3, 2.0), ("x", 3), (True, 4)]:
    t(f"formatweekday{(day, width)}", lambda: tc.formatweekday(day, width))
for width in [0, 1, 2, 3, 4, 9, 10, -1]:
    print(f"header {width}: {tc.formatweekheader(width)!r} {calendar.TextCalendar(4).formatweekheader(width)!r}")
for args in [(2024, 2, 3), (2024, 2, 30), (2024, 2, 30, False), (2024, 2, 0), (2024, 0, 30), (2024, 13, 30),
             ("2024", 1, 20), (2024.5, 1, 20), (-7, 12, 15), (2024, 1, 2.0), (2024, True, 20), (2024, 12, 21, 0)]:
    t(f"formatmonthname{args}", lambda: tc.formatmonthname(*args))
t("formatmonthname withyear=", lambda: tc.formatmonthname(2024, 5, 20, withyear=False))
for week, width in [([(1, 0), (2, 1)], 1), ([], 2), ([(0, 0), (0, 1), (5, 2)], 3), ([(1, 0)], 0), ([(31, 6)], 4)]:
    t(f"formatweek{(week, width)}", lambda: tc.formatweek(week, width))
for args, kw in [((2024, 1, 2.0), {}), ((2024, 1, 3.0), {}), ((2024, 1, 2, 2.0), {}), ((2024, 1, "3"), {}), ((2024, 13), {}),
                 ((2024, 0), {}), ((2024, 1), {"w": 3}), ((2024, 1), {"l": 2}), ((0, 1), {}), ((10000, 12), {}), ((-1, 1), {}),
                 ((2024,), {}), ((2024, 1, 2, 1, 5), {})]:
    t(f"formatmonth{args}{kw}", lambda: tc.formatmonth(*args, **kw))
for args in [(2024, 3.0), (2024, 2, 2.0), (2024, 2, 1, 3.0), (2024, 2, 1, 6, 2.0), (2024, 2, 1, 6, 0), ("2024",), (2024, "3"),
             (0,), (-5,), (10000,)]:
    t(f"formatyear{args}", lambda: tc.formatyear(*args)[:120])

# ---- a subclass's own methods are used ----
class Marked(calendar.TextCalendar):
    def formatday(self, day, weekday, width):
        mark = "*" if weekday >= 5 and day else " "
        return mark + super().formatday(day, weekday, width - 1)
    def formatweekday(self, day, width):
        return super().formatweekday(day, width).upper()
    def formatmonthname(self, theyear, themonth, width, withyear=True):
        return "<" + super().formatmonthname(theyear, themonth, width - 2, withyear) + ">"
print(Marked().formatmonth(2024, 9), end="")
print(Marked(6).formatyear(2024, m=4)[:600])
class Lines(calendar.TextCalendar):
    def formatweek(self, theweek, width):
        return "|" + super().formatweek(theweek, width) + "|"
    def formatweekheader(self, width):
        return "[" + super().formatweekheader(width) + "]"
print(Lines().formatmonth(2024, 10), end="")
print(Lines().formatyear(2024, 2, 1, 2, 2)[:500])
class Short(calendar.TextCalendar):
    def monthdays2calendar(self, year, month):
        return super().monthdays2calendar(year, month)[:2]
    def yeardays2calendar(self, year, width=3):
        return super().yeardays2calendar(year, width)[:1]
print(Short().formatmonth(2024, 10), end="")
print(Short().formatyear(2024))

# ---- the Locale calendars with the C locale ----
lt = calendar.LocaleTextCalendar(locale="C")
print(lt.locale, lt.firstweekday, repr(lt.formatweekday(0, 9)), repr(lt.formatweekday(6, 3)), repr(lt.formatmonthname(2024, 3, 20)))
print(lt.formatmonth(2024, 3), end="")
print(calendar.LocaleTextCalendar(6, "C").formatyear(2024, m=4)[:400])
lh = calendar.LocaleHTMLCalendar(locale="C")
print(lh.locale, lh.formatweekday(2), lh.formatmonthname(2024, 4), lh.formatmonthname(2024, 4, False))
print(isinstance(lt, calendar.TextCalendar), isinstance(lh, calendar.HTMLCalendar), calendar.LocaleTextCalendar.__mro__)
