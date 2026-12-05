# Big ints through the quick ways (o-bigint-speed): +, -, * of a big int with an int or a big int,
# either side, in place too; // and % by an int above 0; results back to small ints where they fit.
big = 2 ** 64
neg = -(2 ** 70) - 12345
print(big + 1, 1 + big, big - 1, 1 - big, big * 3, 3 * big)
print(neg + 7, 7 + neg, neg - 7, 7 - neg, neg * -5, -5 * neg)
print(big + neg, big - neg, big * neg, neg * neg)
print(big - big, type(big - big), big - (big - 5), type(big - (big - 5)))
print(neg + (2 ** 70 + 12345), type(neg + (2 ** 70 + 12345)))
print(big + (2 ** 30 - 1), big - (2 ** 30 - 1), big + 2 ** 40, big - 2 ** 40)
print((2 ** 63) - 1, -(2 ** 63) + 0, type(-(2 ** 63)), (2 ** 63 - 1) + 1)
print(9223372036854775807 + 1, -9223372036854775808 - 1, 9223372036854775807 * 2)
print(big * 0, type(big * 0), big * 1, big * -1, big * (2 ** 31), big * (2 ** 62))
x = big
x += 5
x -= 2 ** 65
x *= -3
print(x)
y = 5
y += big
y *= big
y -= 1
print(y)
print(big // 7, big % 7, neg // 7, neg % 7, neg // 1, neg % 1)
print(neg // 10, neg % 10, -big // 3, -big % 3, (-big - 1) // 2, (-big - 1) % 2)
print(big // (2 ** 30 - 1), big % (2 ** 30 - 1), big // 2 ** 30, big % 2 ** 30)
print(divmod(neg, 1000), divmod(big, 999))
f = 1
for i in range(1, 60):
    f = f * i + 1
print(f, f % 1000003, f // 1000003 % 1000)
s = 0
for i in range(200):
    s += big * i - i
print(s)
print(True + big, big + True, big * False, big - True)
print(big + 0.5, big * 1.5, 0.5 - big)
try:
    big // 0
except ZeroDivisionError as e:
    print("ZeroDivisionError", e)
try:
    big % 0
except ZeroDivisionError as e:
    print("ZeroDivisionError", e)
try:
    big + "a"
except TypeError as e:
    print("TypeError", e)
try:
    big - None
except TypeError as e:
    print("TypeError", e)
class N(int):
    pass
print(N(5) + big, big + N(5), type(N(5) + big))
