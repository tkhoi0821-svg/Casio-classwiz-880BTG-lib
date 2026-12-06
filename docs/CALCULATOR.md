# Calculator guide (CasioMath, CasioCalc, WraithButtonMatrix)

Three pieces, usable separately or together, that turn the LCD into a Casio-style natural-display scientific calculator.

## CasioMath — expression engine
Parses and evaluates a text expression, and can draw it (and its result) as a textbook formula instead of flat text.

```cpp
CasioMath m;
if (m.evaluate("1/2+sqrt(8)/2") == CasioMath::OK) {
  m.drawInput(lcd, 0, 0);          // the expression itself, with a real stacked fraction and root sign
  m.drawResult(lcd, 0, 30);        // the result: exact form (fraction / surd / multiple of pi) when one exists, else decimal
}
```
- Syntax: `+ - * / ^`, implicit multiplication (`2pi`, `3(4+5)`, `2sin(30)`), `%` `!` `²` `³`, parentheses, and the Unicode
  `× ÷ − √ π`. Constants `pi` `e`; variables `A`-`F` `x` `y` `z` `M`; `Ans`. Functions: `sqrt cbrt abs sin cos tan asin
  acos atan sinh cosh tanh ln log exp floor ceil`, and two-argument `mod gcd lcm ncr npr min max`.
- Like a real Casio: `1/2pi` means `1/(2pi)`, and `-2^2` is `-4` (unary minus binds looser than `^`).
- `evaluate()` returns `OK`, `SYNTAX_ERROR` (`errorPos()` points at the offending character), `MATH_ERROR` (divide by
  zero, `sqrt` of a negative number, `asin` out of range...) or `STACK_ERROR` (expression nested too deep, or the
  176-node pool is full — practically unreachable from a keyboard).
- **Exact results**: `isExact()` / `exactParts(&p, &q, &r, &k)` give the value as `p/q * sqrt(r) * pi^k` whenever one
  exists — fractions, surds (`sqrt(8)` → `2√2`), multiples of pi, and the common special angles (`sin(30)` = 1/2,
  `cos(45)` = √2/2, `tan(60)` = √3...). Falls back to a plain decimal (`formatDecimal`, scientific notation beyond
  1e10 / below 1e-3) when no closed form is found.
- `setAngle(DEG|RAD|GRAD)`, `setVar('A', 5.0)`, `commitAns()` after a successful `evaluate()` to make that result `Ans`.
- `measureInput`/`measureResult` give you the pixel box without drawing, for laying out a screen around it.

## CasioCalc — the calculator "app"
Wraps CasioMath with a cursor-editable input line, a scrolling history, and the S⇔D (exact ⇔ decimal) toggle a real
Casio has.

```cpp
CasioCalc calc(lcd, 0, 0, 192, 44);     // region to draw in
calc.typeChar("2"); calc.typeChar("+"); calc.typeChar("3");
calc.enter();                            // evaluate, push to history, commit Ans, clear the line
calc.draw(); lcd.display();              // history (scrolled), then the current line with a live result preview
```
- `typeChar`/`backspace`/`moveCursor` are UTF-8-aware, so they work with `sin(`, `π`, or a pasted Unicode operator as one
  unit. `preview()` re-parses the current line without touching history, which is what `draw()` uses to show a live
  result next to what you are typing.
- History holds `MAX_HISTORY` (8) input/result pairs in a ring buffer; `historyCount()`/`historyInput(i)` read it back.
  `scrollBack(n)` looks at older entries; new input snaps the view back to the latest.
- `setExact(bool)`/`toggleExact()` switch between the exact and decimal forms wherever a result is drawn (S⇔D).
- `draw()` clips to the region you gave the constructor (or `setRegion`), so several calculators (or a calculator next
  to other widgets) can share one screen.

## WraithButtonMatrix — an on-screen keypad for WraithUI
A grid of buttons built on `WraithUI::custom()`, so it needs no changes to WraithUI itself and works with everything
WraithUI already has (focus, themes, fonts).

```cpp
static const char* KEYS[] = {"7","8","9","/", "4","5","6","*", "1","2","3","-", "0",".","=","+"};
WraithButtonMatrix mat(ui, lcd, KEYS, 4, 4);
uint8_t id = mat.create(screen, x, y, w, h);
mat.onPress([](uint8_t index, const char* label, void* user) { ((CasioCalc*)user)->typeChar(label); }, &calc);
```
- `moveKey(KEY_UP|DOWN|LEFT|RIGHT)` moves the selection with wraparound; `press()` fires the callback for the selected
  cell (an empty string `""` label makes a blank, unselectable cell — useful for an irregular keypad shape).
- Created through WraithUI 3 (`create()`), the matrix takes part in focus and key routing: while it has the focus the arrow keys move
  its selection (with wraparound), OK presses and a tap on a key presses it (`WraithUI::setKeyCapture`); BACK leaves it. It installs the
  widget's event callback, so take results with `onPress`, not `ui.on`. `moveKey`/`press`/`draw` can also be called directly from your own key
  handler when the matrix is the only interactive element on a dedicated screen (see `examples/Calculator`, which draws everything itself).

## WraithCalc — the same calculator as a WraithUI view
`WraithMath.h` (`WraithCalc`) puts an expression editor and the natural display inside a WraithUI screen (live result, Ans, S<>D); see
`docs/WRAITHUI.md` and `examples/WraithCalculator`. `CasioMath::CASIO_MAX_INPUT` (150) is the longest expression.

## Putting it together
`examples/Calculator` shows a full 5x5 scientific keypad (trig, powers, roots, S⇔D, Ans) driving a `CasioCalc` on the
top 44 pixels of the screen, laid out as history + input + live preview + keypad. Not run on hardware yet — verified
on a host PC: several hundred unit checks across the parser, exact-value math, special angles, error handling, the calculator app's
editing/history/Ans, and the button matrix's navigation, plus the example itself compiled and run under
AddressSanitizer + UndefinedBehaviorSanitizer with several key sequences (`extras/host_test/smoke.py`).
