# CPython 3.11's limit on the digits of an int as decimal text, either way (sys.set_int_max_str_digits):
# powers of two as bases have none, a sign is no digit, 0 is no limit, and under 640 is refused.
import sys
big = 10 ** 5000
for f in [lambda: str(big), lambda: repr(big), lambda: f"{big}", lambda: f"{big:,}", lambda: "%d" % big, lambda: int("7" * 5000), lambda: str(-big), lambda: hex(big)[:10], lambda: format(big, "x")[:5], lambda: int("1" * 5000, 16) > 0, lambda: int("1" * 5000, 10)]:
    try:
        r = f()
        print("ok", r if isinstance(r, bool) or len(str(r)) < 20 else len(r))
    except ValueError as e:
        print("ValueError", e)
print(sys.get_int_max_str_digits(), sys.int_info.default_max_str_digits, sys.int_info.str_digits_check_threshold)
for n in [100, 640, 0, 5000, -1]:
    try:
        sys.set_int_max_str_digits(n)
        print("set", n, sys.get_int_max_str_digits())
    except ValueError as e:
        print("ValueError", e)
sys.set_int_max_str_digits(5000)
print(len(str(10 ** 4999)), len(str(-10 ** 4999)))
try:
    str(10 ** 5000)
except ValueError as e:
    print(e)
sys.set_int_max_str_digits(0)
print(len(str(10 ** 9000)))
sys.set_int_max_str_digits(4300)
print(len(str(10 ** 4299)), len(str(10 ** 640)))
try:
    sys.set_int_max_str_digits(maxdigits=700)
    print(sys.get_int_max_str_digits())
except Exception as e:
    print(type(e).__name__, e)
