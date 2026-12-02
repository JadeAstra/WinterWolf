# repr() of floats as CPython writes them, the fewest digits that read back as each: large whole
# ones among them (63050394783186944.0 is 6.305039478318694e+16), and JSON's the same.
import random, struct
r = random.Random(11)
vals = [6.305039478318694e+16, 9.232379236109517e+18, 1e16, 2.0**53, 2.0**53 + 2, 2.0**54, 9007199254740993.0, 1e15, 123456789012345680.0, 1e22, 1e23, 2.0**63, -2.0**60, 4.5e15]
for _ in range(30000):
    vals.append(float(r.randrange(10**15, 10**19)))
    vals.append(struct.unpack('<d', struct.pack('<Q', r.getrandbits(64)))[0])
out = [repr(v) for v in vals if v == v]
import json
out.append(json.dumps([v for v in vals[:200] if v == v and abs(v) != float("inf")]))

print(len(out), sum(len(x) for x in out))
for line in out[:3000]:
    print(line)
print(out[-1])
