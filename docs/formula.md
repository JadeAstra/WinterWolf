# Formula

`import Formula.*` gives a program a spreadsheet's formulas: a game's stat table, a tool's settings
sheet, a table with computed columns. Numbers are doubles, text compares without regard to case, and an
error is a value. The full guide, the language and every rule, is `docs/formula.html`, and every function
is in `docs/formula-functions.html` (open them from a copy of the repository: GitHub shows `.html` as text).

## Working one out

```ww
import Formula.*

println(Formula.evaluate("ROUND(2.345, 2) * 2"))          // prints: 4.7
println(Formula.evaluate("IF(3 > 2, \"yes\", \"no\")"))   // prints: yes
println(Formula.evaluate("1 / 0"))                        // prints: #DIV/0!
val tree = Formula.parse("MAX(1, 2, 3) * 10")           // parsed once, worked out often
println(tree.evaluate())                                  // prints: 30
```

## A workbook

```ww
import Formula.*

val book = Workbook()
val sheet = book.sheet("Prices")
sheet["A1"] = "4"
sheet["A2"] = "5.5"
sheet["A3"] = "=SUM(A1:A2)"
println(sheet.value("A3"))        // prints: 9.5
sheet["A1"] = "10"
println(sheet.value("A3"))        // prints: 15.5
```

An edit works out the formulas that read what it changed, and no others.

## Functions of one's own

```ww
import Formula.*

val functions = FormulaFunctions()
functions.add("damage") { args -> args[0].number * (1.0 - args[1].number) }
println(Formula.evaluate("DAMAGE(100, 0.25)", FormulaContext(functions)))   // prints: 75
```

A `FormulaContext` is also where a program answers for its own cells, names and calls.
