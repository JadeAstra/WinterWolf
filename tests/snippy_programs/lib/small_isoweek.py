# ISO weeks: date.isocalendar, strftime's %G %g %V %u, and strptime from %G %V with %u/%a/%A,
# over many dates and at the edges of the calendar.
import datetime, time, random

def iso(y, m, d):
    dt = datetime.date(y, m, d)
    c = dt.isocalendar()
    # (datetime's own strftime is left out: it writes years below 1000 with four digits.)
    return '%04d-%02d-%02d %d-W%02d-%d %s %s' % (y, m, d, c[0], c[1], c[2], time.strftime('%g', dt.timetuple()),
                                                  time.strftime('%G %V %u', dt.timetuple()))

for y in [1, 2, 4, 100, 400, 1582, 1900, 1970, 1999, 2000, 2004, 2009, 2010, 2015, 2020, 2021, 2024, 2026, 2027, 9998, 9999]:
    for m, d in [(1, 1), (1, 2), (1, 3), (1, 4), (1, 5), (1, 7), (1, 8), (12, 24), (12, 28), (12, 29), (12, 30), (12, 31)]:
        print(iso(y, m, d))
rnd = random.Random(1215)
for i in range(400):
    o = rnd.randint(1, datetime.date.max.toordinal())
    dt = datetime.date.fromordinal(o)
    print(iso(dt.year, dt.month, dt.day))
c = datetime.date(2026, 12, 15).isocalendar()
print(c, c.year, c.week, c.weekday, type(c).__name__, tuple(c))

for text, fmt in [('2026 51 2', '%G %V %u'), ('2020 53 7', '%G %V %u'), ('2021 53 1', '%G %V %u'), ('2015 01 1', '%G %V %u'),
                  ('2009 53 Sun', '%G %V %a'), ('1 01 1', '%G %V %u'), ('0001 01 Monday', '%G %V %A'), ('9999 52 5', '%G %V %u'),
                  ('9999 52 7', '%G %V %u'), ('2026 00 1', '%G %V %u'), ('2026 54 1', '%G %V %u'), ('2026 10', '%G %V'),
                  ('2026 10 3', '%Y %V %u'), ('2026 3', '%G %u'), ('2004 W01-1', '%G W%V-%u'), ('2008 1 1', '%G %V %w'),
                  ('2026 10 3 12:30', '%G %V %u %H:%M')]:
    try:
        r = datetime.datetime.strptime(text, fmt)
        print(repr(text), repr(fmt), r, r.isocalendar())
    except ValueError as e:
        print(repr(text), repr(fmt), 'ValueError:', e)
    try:
        t = time.strptime(text, fmt)
        print('   ', t[:3], t[6], t[7])
    except ValueError as e:
        print('   ValueError:', e)
for i in range(150):
    o = rnd.randint(1, datetime.date.max.toordinal() - 7)
    dt = datetime.date.fromordinal(o)
    s = '%04d-%02d-%d' % tuple(dt.isocalendar())
    back = datetime.datetime.strptime(s, '%G-%V-%u').date()
    print(s, back == dt, time.strptime(s, '%G-%V-%u')[7])
for text, fmt in [('xx', '%G %V'), ('10', '%V'), ('10 3', '%V %u'), ('0000 53 1', '%G %V %u'), ('2026 10 3 2026', '%G %V %u %Y'), ('2026 10 3 100', '%G %V %u %j'),
                  ('2026 3 1', '%Y %U %w'), ('2026 10 3 5', '%G %V %u %m'), ('2026 3', '%G %a'), ('2026 10 3', '%G %V %w'), ('2026 10 3', '%G %U %u'),
                  ('2026 10 3', '%Y %V %w'), ('10 2026 3', '%V %G %u'), ('2026 10 3 2025', '%G %V %u %y'), ('2026 53 1', '%G %V %u'), ('2026 52 7', '%G %V %u'),
                  ('2020 53 1', '%G %V %u'), ('2026 10 0', '%G %V %w'), ('2026 10 Mon 3', '%G %V %a %u'), ('0000 01 1', '%G %V %u'), ('0001 01 1 2', '%G %V %u %d'),
                  ('2026 05 3', '%G %V %A'), ('26 10 3', '%y %V %u'), ('2026 10 3 100', '%Y %V %u %j'), ('100 10 3', '%j %V %u'), ('2026 100 10', '%G %j %V'),
                  ('2026 100', '%G %j'), ('10 100', '%V %j'), ('26 10 3 2026', '%y %V %u %G'), ('2026 10 3 26', '%G %V %u %y'), ('0000 52 7', '%G %V %u'),
                  ('2026 10 3 13 PM', '%G %V %u %I %p'), ('2026 10 3 Feb', '%G %V %u %b')]:
    for f in (time.strptime, datetime.datetime.strptime):
        try:
            r = f(text, fmt)
            print(repr(text), repr(fmt), tuple(r)[:8] if f is time.strptime else r)
        except ValueError as e:
            print(repr(text), repr(fmt), 'ValueError:', e)
for y in range(1990, 2040):
    print(y, datetime.date(y, 12, 28).isocalendar()[1], end='; ')
print()
