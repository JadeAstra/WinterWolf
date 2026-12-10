# HTMLCalendar as CPython 3.14 writes it: formatday, formatweek, formatweekday, formatweekheader,
# formatmonthname, formatmonth and formatyear for each first weekday, a year's page as bytes in
# several encodings, its css classes changed on a subclass and on an object, a subclass's own
# methods used, and arguments of the wrong kind.
import calendar

def t(label, f):
    try:
        r = f()
        print(label, repr(r))
    except Exception as e:
        print(label, type(e).__name__, e)

h = calendar.HTMLCalendar()
print(h.cssclasses, h.cssclasses_weekday_head, h.cssclass_noday, h.cssclass_month_head, h.cssclass_month, h.cssclass_year_head, h.cssclass_year)
print(calendar.HTMLCalendar.cssclasses is calendar.HTMLCalendar.cssclasses_weekday_head)
for args in [(0, 0), (1, 0), (31, 6), (-3, 2), (True, 1), (5.0, 1), ("x", 0), (5, 7), (0, 9), (None, 0)]:
    t(f"formatday{args}", lambda: h.formatday(*args))
for args in [0, 6, -1, 7, "x"]:
    t(f"formatweekday({args!r})", lambda: h.formatweekday(args))
for week in [[], [(1, 0)], [(0, 5), (0, 6)], [(i + 1, i) for i in range(7)]]:
    t(f"formatweek {week}", lambda: h.formatweek(week))
for fw in range(7):
    print(fw, calendar.HTMLCalendar(fw).formatweekheader())
for args in [(2024, 1), (2024, 1, False), ("2024", 1), (2024.5, 2), (2024, 0), (2024, 13), (-3, 12)]:
    t(f"formatmonthname{args}", lambda: h.formatmonthname(*args))
t("formatmonthname withyear=", lambda: h.formatmonthname(2024, 6, withyear=False))
for year, month, fw in [(2024, 2, 0), (2023, 12, 6), (1, 1, 0), (9999, 12, 3), (2026, 7, 2)]:
    print(f"== {year} {month} fw={fw}")
    print(calendar.HTMLCalendar(fw).formatmonth(year, month), end="")
print(h.formatmonth(2024, 5, withyear=False), end="")
print(h.formatmonth(2024, 5, False), end="")
for args in [(2024, 13), (2024, 0), (2024, "5")]:
    t(f"formatmonth{args}", lambda: h.formatmonth(*args))
print(h.formatyear(2024))
print(calendar.HTMLCalendar(6).formatyear(2023, 4))
for width in [0, 1, 2, 5, 12, 13, -2]:
    s = h.formatyear(2025, width)
    print("width", width, len(s), s.count("<tr><td>"), s.count("</td></tr>"), s[:140])
for args in [(2024, 2.0), (2024, "2"), ("2024",)]:
    t(f"formatyear{args}", lambda: h.formatyear(*args)[:150])
t("formatyear width=", lambda: h.formatyear(2024, width=6)[:150])

# ---- the year's page ----
page = h.formatyearpage(2024)
print(type(page).__name__, len(page))
print(page.decode()[:700])
print(page.decode()[-80:])
for args, kw in [((2024, 2, "x.css", "ascii"), {}), ((2024,), {"css": None}), ((2024,), {"encoding": "latin-1"}),
                 ((2024, 4), {"css": "a\"b.css"}), ((2024,), {"width": 6, "encoding": "utf-16"})]:
    p = h.formatyearpage(*args, **kw)
    print(args, kw, type(p).__name__, len(p), p[:60])
    print(p.decode(kw.get("encoding", args[3] if len(args) > 3 else "utf-8"))[:420])
t("formatyearpage bad encoding", lambda: h.formatyearpage(2024, encoding="nope"))

# ---- css classes and subclasses ----
class Red(calendar.HTMLCalendar):
    cssclasses = ["r0", "r1", "r2", "r3", "r4", "r5 weekend", "r6 weekend"]
    cssclass_noday = "none"
    cssclass_month_head = "mhead"
    cssclass_month = "mtable"
    cssclass_year_head = "yhead"
    cssclass_year = "ytable"
r = Red(6)
print(r.formatweek([(0, 6), (1, 0), (2, 1)]), r.formatweekday(2), r.formatmonthname(2024, 5, withyear=False))
print(r.formatmonth(2024, 3), end="")
print(r.formatyear(2024, 6)[:700])
h2 = calendar.HTMLCalendar()
h2.cssclasses_weekday_head = ["a", "b", "c", "d", "e", "f", "g"]
h2.cssclass_noday = "blank"
print(h2.formatweekheader(), h2.formatday(0, 3), calendar.HTMLCalendar().formatweekheader())
class Linked(calendar.HTMLCalendar):
    def formatday(self, day, weekday):
        if day == 0:
            return "<td></td>"
        return f'<td><a href="#{day}">{day}</a></td>'
    def formatweekday(self, day):
        return f"<th>{calendar.day_abbr[day][0]}</th>"
    def formatmonthname(self, theyear, themonth, withyear=True):
        return f"<caption>{calendar.month_name[themonth]}{' ' + str(theyear) if withyear else ''}</caption>"
print(Linked().formatmonth(2024, 2), end="")
print(Linked(3).formatyear(2024, 12)[:600])
print(Linked().formatyearpage(2024, 3, None)[:300])
