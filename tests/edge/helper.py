# What tests/scripts_snippy_edge.ww imports: a Snippy module seen from WinterWolf.
calls = []

def double(n):
    calls.append(n)
    return n * 2

def summary(d):
    return sorted(d.items())

class Counter:
    def __init__(self, start=0):
        self.n = start

    def bump(self, by=1):
        self.n += by
        return self.n

def fails(x):
    return {}[x]
