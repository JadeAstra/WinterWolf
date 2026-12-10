# calendar.main(args), the command line, as CPython 3.14 answers it: a month and a year as text with
# its widths, lines, spacing, months and first weekday; a year's HTML page; its help; and its errors
# (the usage and message go to stderr; SystemExit's code is printed here).
import calendar
import sys

def run(args):
    print("== main", args)
    sys.stdout.flush()
    try:
        r = calendar.main(args)
        sys.stdout.flush()
        print("-> returned", r)
    except SystemExit as e:
        sys.stdout.flush()
        print("-> SystemExit", e.code)
    except Exception as e:
        print("->", type(e).__name__, e)

run(["2024", "2"])
run(["-w", "3", "-l", "2", "2024", "2"])
run(["-f", "6", "-m", "4", "-s", "2", "1999"])
run(["--first-weekday", "6", "--width", "1", "--lines", "0", "2024", "1"])
run(["--months", "2", "--spacing", "10", "2025"])
run(["-t", "html", "-c", "my.css", "2024"])
run(["--type", "html", "--css", "x.css", "-f", "3", "2023"])
run(["-t", "text", "-e", "ascii", "2024", "3"])
run(["-f", "9", "2024", "1"])
run(["-w", "0", "2024", "1"])
run(["1", "1"])
run(["9999", "12"])
run(["0", "1"])
run(["2024", "13"])
run(["2024", "0"])
run(["-t", "html", "2024", "1"])
run(["-L", "C", "2024", "3"])
run(["x"])
run(["2024", "x"])
run(["-t", "pdf"])
run(["--bogus"])
run(["-w"])
run(["2024", "1", "3"])
run(["-L", "C", "-e", "ascii", "2024"])
run(["-L", "C", "-e", "utf-8", "-t", "html", "2023"])
run(["-t", "html", "2024", "0"])
run(["-e", "nope", "2024", "1"])
run(["-t", "html", "-e", "nope", "2024"])
run(["-t", "html", "-e", "ascii", "2022"])
run(["-h"])
