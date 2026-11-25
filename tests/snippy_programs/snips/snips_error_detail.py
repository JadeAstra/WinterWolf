# A port of Snips' SnippyErrorDetailTest.kt (the Snippy plan, part 5.4, step 5): a failed
# attribute or method access names what is missing and on what type. Snips checks its error
# detail holds both names; here Python's whole message is printed, and it is the one kept.

print("-- missingMethodNamesTheAttributeAndType")
class RBTree:
    def __init__(self):
        self.root = None
t = RBTree()
try:
    t.put("a", "b")
except Exception as e:
    print(type(e).__name__, e)
    print("put" in str(e), "RBTree" in str(e))

print("-- missingAttributeReadNamesTheAttributeAndType")
class Box:
    def __init__(self):
        self.x = 1
b = Box()
try:
    b.y
except Exception as e:
    print(type(e).__name__, e)
    print("y" in str(e), "Box" in str(e))
