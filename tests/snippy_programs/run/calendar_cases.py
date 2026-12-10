# calendar's functions, classes and errors as CPython 3.14 gives them: leap years and weekdays over
# the whole range and past it, monthrange and monthcalendar, timegm, the names of days and months,
# Day and Month, the old names January and February, setfirstweekday and the errors' words, the
# iterators of Calendar for each first weekday, at year 1 and 9999, and arguments of the wrong kind.
import calendar
import datetime
import warnings

def t(label, f):
    try:
        r = f()
        print(label, repr(r))
    except Exception as e:
        print(label, type(e).__name__, e)

# ---- isleap, leapdays, weekday, monthrange ----
print([y for y in range(1890, 2110) if calendar.isleap(y)])
print([calendar.isleap(y) for y in (0, 1, 4, 100, 400, 1600, 1700, 9999, 10000, -1, -4, -100, -400, True)])
for y1, y2 in [(1, 9999), (2000, 2001), (2001, 2000), (0, 0), (-500, 500), (1900, 1900), (1899, 1901), (4, 5), (3, 4)]:
    print("leapdays", y1, y2, calendar.leapdays(y1, y2))
for args in [(2024, 1, 1), (1, 1, 1), (9999, 12, 31), (1970, 1, 1), (2000, 2, 29), (0, 1, 1), (-1, 12, 31),
             (10000, 2, 29), (12345, 6, 7), (-401, 3, 1), (1582, 10, 15), (2023, 2, 29), (2023, 13, 1), (2023, 0, 1),
             (2023, 1, 0), (2023, 1, 32), (2023.0, 1, 1), (2023, 1.0, 1), (2023, 1, 1.0), ("2023", 1, 1), (True, 1, 1)]:
    t(f"weekday{args}", lambda: calendar.weekday(*args))
print([int(calendar.weekday(2024, m, 13)) for m in range(1, 13)])
for args in [(2024, 1), (2024, 2), (2023, 2), (1900, 2), (2000, 2), (1, 1), (9999, 12), (0, 2), (-1, 2), (10000, 2),
             (2024, 0), (2024, 13), (2024, -1), (2024, True), (2024, 2.0), (2024, "2"), (2024.0, 2), (2024, None)]:
    t(f"monthrange{args}", lambda: calendar.monthrange(*args))
for y in [2024, 2023, 1, 9999]:
    for m in [1, 2, 6, 12]:
        print("monthcalendar", y, m, calendar.monthcalendar(y, m))
t("monthcalendar 13", lambda: calendar.monthcalendar(2024, 13))

# ---- timegm ----
for tup in [(1970, 1, 1, 0, 0, 0), (2024, 2, 29, 12, 30, 15), (1969, 12, 31, 23, 59, 59), (1, 1, 1, 0, 0, 0),
            (9999, 12, 31, 23, 59, 59), (2024, 1, 40, 0, 0, 0), (2024, 1, 1, 25, 61, 61), (2024, 1, 1, -1, 0, 0),
            (2024, 1, 1, 0, 0, 0.5), (2000, 1, 1, 0, 0, 0, 5, 1, 0), [2020, 5, 6, 7, 8, 9], (2024, 13, 1, 0, 0, 0),
            (2024, 1, 1), (2024, 1, 1, 0, 0), (0, 1, 1, 0, 0, 0), (2024, 1, 1, 0, 0, "x")]:
    t(f"timegm{tup}", lambda: calendar.timegm(tup))
print(calendar.timegm(datetime.datetime(2021, 3, 4, 5, 6, 7).utctimetuple()), calendar.timegm(datetime.date(2021, 3, 4).timetuple()))

# ---- the names ----
for names in [calendar.day_name, calendar.day_abbr, calendar.month_name, calendar.month_abbr]:
    print(type(names).__name__, len(names), list(names), names[0], names[-1], names[1:3], names[::-3], names.format)
    t("  [99]", lambda: names[99])
    t("  ['x']", lambda: names["x"])
print(calendar.weekheader(1), calendar.weekheader(2), calendar.weekheader(3), calendar.weekheader(4), calendar.weekheader(9), sep="|")
print(repr(calendar.weekheader(0)), repr(calendar.weekheader(12)))
print(calendar.mdays, calendar.EPOCH, calendar.error is ValueError, type(calendar.c).__name__)
print(calendar.formatstring(["a", "bb", "ccc"]) + "|", calendar.formatstring(["a", "bb"], 4) + "|", calendar.formatstring(["a", "bb"], 4, 0) + "|")
calendar.format(["x", "y"], 3, 1)
calendar.format(["x", "y"])
print(calendar.week([(1, 0), (2, 1), (0, 2)], 3) + "|")
calendar.prweek([(10, 5), (0, 6)], 2)
print("|")

# ---- Day and Month ----
print(list(calendar.Day), list(calendar.Month), len(calendar.Day), len(calendar.Month))
print(calendar.MONDAY, repr(calendar.SUNDAY), str(calendar.MAY), f"{calendar.MAY}", f"{calendar.MAY:>4}", "%s %d %r" % ((calendar.FRIDAY,) * 3))
print(calendar.Day(3), calendar.Day["FRIDAY"], calendar.Month(12) is calendar.DECEMBER, calendar.Month.MAY.value, calendar.Day.SUNDAY.name)
print(calendar.MONDAY + 1, calendar.DECEMBER - calendar.JANUARY, calendar.MONDAY == 0, hash(calendar.TUESDAY) == hash(1), isinstance(calendar.MAY, int))
print(type(calendar.MONDAY).__name__, calendar.Day.__module__, calendar.Month.__qualname__, [m.name for m in calendar.Month][-3:])
print(3 in calendar.Day, 7 in calendar.Day, calendar.MAY in calendar.Month, calendar.MAY in calendar.Day, repr(calendar.Day), repr(calendar.Month))
for f in [lambda: calendar.Day(7), lambda: calendar.Month(0), lambda: calendar.Month(13), lambda: calendar.Day["Monday"]]:
    t("enum", f)
print(calendar.weekday(2024, 1, 1) is calendar.MONDAY, type(calendar.monthrange(2024, 5)[0]).__name__, calendar.monthrange(2024, 5))
with warnings.catch_warnings(record=True) as caught:
    warnings.simplefilter("always")
    print(calendar.January, calendar.February, type(calendar.January).__name__)
    print([(w.category.__name__, str(w.message)) for w in caught])
for name in ["March", "Monday", "Nothing", "january"]:
    t(name, lambda: getattr(calendar, name))
print(sorted(calendar.__all__))
print(hasattr(calendar, "main"), hasattr(calendar, "Calendar"), callable(calendar.firstweekday))

# ---- errors ----
print(calendar.IllegalMonthError.__mro__, calendar.IllegalWeekdayError.__mro__)
for e in [calendar.IllegalMonthError(13), calendar.IllegalMonthError("x"), calendar.IllegalMonthError(None),
          calendar.IllegalWeekdayError(7), calendar.IllegalWeekdayError(-1.5)]:
    print(type(e).__name__, str(e), repr(e), e.args, getattr(e, "month", getattr(e, "weekday", None)))
for f in [lambda: calendar.IllegalMonthError(), lambda: calendar.IllegalMonthError(1, 2), lambda: calendar.IllegalWeekdayError(),
          lambda: calendar.IllegalWeekdayError(m=1)]:
    t("init", f)
try:
    calendar.monthrange(2024, 13)
except IndexError as e:
    print("caught as IndexError:", e)
try:
    calendar.monthrange(2024, 13)
except calendar.IllegalMonthError as e:
    print("caught as IllegalMonthError:", e.month)

# ---- setfirstweekday, firstweekday ----
for fw in [6, 0, 3, -1, 7, 1.5, "x", None, True]:
    t(f"setfirstweekday({fw!r})", lambda: calendar.setfirstweekday(fw))
    print("  firstweekday now", end=" ")
    t("", lambda: calendar.firstweekday())
calendar.setfirstweekday(calendar.SUNDAY)
print(calendar.firstweekday(), calendar.weekheader(2), calendar.monthcalendar(2024, 6)[0])
print(calendar.month(2024, 6), end="")
calendar.setfirstweekday(0)

# ---- Calendar: its first weekday and the iterators ----
for fw in [0, 1, 2, 3, 4, 5, 6, 7, -1, 13]:
    c = calendar.Calendar(fw)
    print("fw", fw, c.firstweekday, c.getfirstweekday(), list(c.iterweekdays()))
    print("  days", list(c.itermonthdays(2024, 2)))
    print("  days2", list(c.itermonthdays2(2023, 10))[:9])
    print("  days3", list(c.itermonthdays3(2024, 1))[:3], list(c.itermonthdays3(2024, 12))[-3:])
    print("  days4", list(c.itermonthdays4(2024, 3))[:2], list(c.itermonthdays4(2024, 3))[-2:])
    print("  dates", [str(d) for d in c.itermonthdates(2025, 7)][:3], len(list(c.itermonthdates(2025, 7))))
    print("  weeks", [len(w) for w in c.monthdayscalendar(2015, 2)], c.monthdays2calendar(2024, 9)[0])
c = calendar.Calendar()
c.firstweekday = 2
print(c.firstweekday, c.getfirstweekday())
c.setfirstweekday(10)
print(c.firstweekday)
for fw in [1.5, "x", None]:
    c = calendar.Calendar(fw)
    t(f"Calendar({fw!r}).iterweekdays", lambda: list(c.iterweekdays()))
    t(f"Calendar({fw!r}).getfirstweekday", lambda: c.getfirstweekday())
t("Calendar(firstweekday=3)", lambda: calendar.Calendar(firstweekday=3).firstweekday)
t("Calendar(1, 2)", lambda: calendar.Calendar(1, 2))
t("Calendar(x=1)", lambda: calendar.Calendar(x=1))

# ---- year 1 and 9999, and past them ----
for fw in [0, 6, 3]:
    c = calendar.Calendar(fw)
    print("fw", fw, "year 1", list(c.itermonthdays3(1, 1))[:2], list(c.itermonthdays(1, 1))[:2], list(c.itermonthdays4(1, 1))[0])
    print("fw", fw, "year 9999", list(c.itermonthdays3(9999, 12))[-2:], list(c.itermonthdays2(9999, 12))[-2:])
    t("  dates 1/1", lambda: [str(d) for d in c.itermonthdates(1, 1)][:2])
    t("  dates 9999/12", lambda: [str(d) for d in c.itermonthdates(9999, 12)][-2:])
    t("  monthdates 1/1", lambda: str(c.monthdatescalendar(1, 1)[0][0]))
    t("  monthdates 9999/12", lambda: str(c.monthdatescalendar(9999, 12)[-1][-1]))
    t("  yeardates 1", lambda: str(c.yeardatescalendar(1)[0][0][0][0]))
    t("  yeardates 9999", lambda: str(c.yeardatescalendar(9999)[-1][-1][-1][-1]))
    t("  dates 0/12", lambda: list(c.itermonthdates(0, 12)))
    t("  days3 0/12", lambda: list(c.itermonthdays3(0, 12))[-1])
    t("  days 10000/1", lambda: list(c.itermonthdays(10000, 1))[:8])

# ---- the year's tables ----
c = calendar.Calendar(6)
for width in [1, 2, 3, 4, 5, 6, 12, 13, -1]:
    rows = c.yeardayscalendar(2024, width)
    print("width", width, [len(r) for r in rows], rows[0][0][0] if rows else None)
print(c.yeardays2calendar(2023, 4)[1][2][4], [str(d) for d in c.yeardatescalendar(2023, 6)[1][5][-1]])
print(c.yeardayscalendar(2023, width=2)[5][1][-1], c.yeardays2calendar(2023, width=12)[0][11][0])
for f in [lambda: c.yeardayscalendar(2024, 0), lambda: c.yeardayscalendar(2024, 2.0), lambda: c.yeardays2calendar(2024, "x"),
          lambda: c.yeardatescalendar(2024, None), lambda: list(c.itermonthdays(2024, 0)), lambda: list(c.itermonthdays2(2024, 13)),
          lambda: list(c.itermonthdays3(2024, 13)), lambda: list(c.itermonthdays4(2024, 0)), lambda: list(c.itermonthdates(2024, 13)),
          lambda: list(c.itermonthdays(2024, 1.0)), lambda: list(c.itermonthdays(2024.0, 1)), lambda: list(c.itermonthdays("2024", 1)),
          lambda: c.monthdayscalendar(2024, "1"), lambda: list(c.itermonthdays3(2024, True))[:2]]:
    t("bad", f)

# ---- a subclass's own iterators are used ----
class Shifted(calendar.Calendar):
    def itermonthdays(self, year, month):
        for d in super().itermonthdays(year, month):
            yield d * 10
    def itermonthdays3(self, year, month):
        for y, m, d in super().itermonthdays3(year, month):
            yield y, m, min(d, 28)
s = Shifted()
print(s.monthdayscalendar(2024, 2)[0], list(s.itermonthdays2(2024, 2))[:5], s.monthdays2calendar(2024, 2)[0][:3])
print(list(s.itermonthdays4(2024, 1))[-3:], [str(d) for d in s.itermonthdates(2024, 1)][-3:])
