# Logic Gates Lab

Logic gates with P, Q, R, S together: AND, OR, NOT, XOR (⊕), IMPLIES (→), IFF (↔), NAND, NOR.
Implemented in two languages: JavaScript (web) and C++. Expressions can combine any of P, Q, R, S with parentheses.

Example: `(P AND Q) → (R OR S)`

- `index.html` — web page (open in browser, no install). Has buttons for ⊕ → ↔
- `logic_gates.cpp` — build: `g++ -std=c++17 logic_gates.cpp -o gates && ./gates`

In the terminal you can type `^` for ⊕, `->` for →, `<->` for ↔.

Output is shown as T (true) / F (false) instead of 1 / 0.
