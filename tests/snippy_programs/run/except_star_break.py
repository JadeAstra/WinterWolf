# break, continue and return may not leave an except* block (a loop inside it may be left).
cases = [
    "for i in range(2):\n    try:\n        pass\n    except* KeyError:\n        break\n",
    "for i in range(2):\n    try:\n        pass\n    except* KeyError:\n        continue\n",
    "def f():\n    try:\n        pass\n    except* KeyError:\n        return 1\n",
    "try:\n    pass\nexcept* KeyError:\n    break\n",
    "try:\n    pass\nexcept* KeyError:\n    for j in range(2):\n        break\n    while True:\n        continue\n",
    "try:\n    pass\nexcept* KeyError:\n    def g():\n        return 1\n    class C:\n        pass\n",
    "for i in range(2):\n    try:\n        pass\n    except KeyError:\n        break\n",
    "try:\n    pass\nexcept* KeyError:\n    pass\nfinally:\n    pass\nfor i in range(1):\n    break\n",
]
for src in cases:
    try:
        compile(src, "case", "exec")
        print("ok")
    except SyntaxError as e:
        print(e.msg, e.lineno, e.offset)
