# LL(1) parser, parsing table, and string acceptance

## Problem statement

Given a context-free grammar and a set of input strings, compute FIRST and FOLLOW, construct the predictive parsing table, and determine whether each string belongs to the grammar. Show every stack/input/action configuration so the parsing decision can be followed step by step.

This program reads terminals as whitespace-separated tokens. `@` represents epsilon and `$` is reserved as the end marker. The grammar must be supplied in an LL(1)-compatible form. The program reports table conflicts and refuses to make deterministic parsing decisions when a conflict exists.

## Program file

`parser.py` is the complete, commented Python 3 implementation. It uses only the Python standard library.

Run it from this folder:

```text
python3 parser.py input.txt output.txt
```

The output path is optional. If omitted, results are written to `output.txt` in the current folder.

## Input file format

The input is UTF-8 plain text. Blank lines and lines whose first non-space character is `#` are ignored.

```text
start-symbol
number-of-production-lines
production-line 1
...
production-line n
number-of-test-strings
test-string 1
...
test-string m
```

Each production line has `LHS -> alternative | alternative`. Put spaces between every grammar symbol; alternatives are split on `|`. Use `@` as the only symbol in an epsilon alternative. The start symbol must have a production. Every input string is one line of whitespace-separated terminals. Terminals are symbols that occur on right sides but never on any left side. Empty test strings are not supported by the line reader in this version.

### Example input

The included `input.txt` defines the standard expression grammar and six test strings:

```text
E
5
E -> T E_tail
E_tail -> + T E_tail | @
T -> F T_tail
T_tail -> * F T_tail | @
F -> ( E ) | id
5
id + id * id
( id + id ) * id
id + * id
( id
id id
```


## Output file format and example

Output is UTF-8 plain text with sections for numbered productions, FIRST sets, FOLLOW sets, the full table (including empty cells), grammar conflict status, and one trace per test. Each trace row contains step number, stack (top at the right), remaining input, and action. Final result is `ACCEPTED` or `REJECTED`. `output.txt` is a generated example for the included input.

For the first test, the trace begins like this (the full trace is in `output.txt`):

```text
Test 1: id + id * id
Step | Stack (top at right) | Remaining input | Action
   1 | $ E                     | id + id * id $   | Use E -> T E_tail
   2 | $ E_tail T              | id + id * id $   | Use T -> F T_tail
   3 | $ E_tail T_tail F       | id + id * id $   | Use F -> id
   4 | $ E_tail T_tail id      | id + id * id $   | Match id; pop stack and advance input
...
RESULT: ACCEPTED
```

## Discussion of the program and algorithm

1. `read_problem` removes comments, reads the start symbol, productions and test strings, splits alternatives, and discovers nonterminals and terminals.
2. `first_of_sequence` computes FIRST for an arbitrary right-side sequence. It adds terminals in order and continues past nullable symbols; `@` is included only if the whole sequence can derive epsilon.
3. `compute_first` repeatedly applies the production rules until no FIRST set changes. This is a fixed-point algorithm, so it also handles indirect derivations and nullable chains.
4. `compute_follow` starts with `$` in FOLLOW(start). For each nonterminal in a production, it adds FIRST of the suffix (excluding epsilon), and if that suffix is nullable, adds FOLLOW of the production's left side. It repeats until stable.
5. `build_table` places `A -> α` in each `M[A,a]` for `a` in FIRST(α). If α is nullable, it also places the production in columns from FOLLOW(A). More than one production in a cell is reported as a conflict, meaning the grammar is not LL(1).
6. `parse_one` initializes the stack to `$ start` and appends `$` to the input. A terminal on top must match the lookahead. A nonterminal uses the matching table cell, pushes the right side in reverse order, and does not push epsilon. The parser accepts only when both stack and input reach `$`. Missing cells, mismatches, and unknown input terminals reject with an explanatory trace row.
7. `render` writes all intermediate sets, table cells, conflict information, and every test's parsing trace into the output file.
8. `main` handles command-line paths, runs the algorithm, and reports malformed input without a traceback.

## Test cases

The sample input includes a valid identifier expression, a valid parenthesized expression, and invalid strings with a missing operand, missing closing parenthesis, and adjacent identifiers. Add/remove test lines by updating the count and keeping one test per line. The grammar itself is supplied as input, so a separate grammar-conflict example can be tested by replacing the sample productions with `S -> a A | a B`, `A -> x`, `B -> y`; the output then identifies the conflicting `M[S,a]` entry and marks tests as rejected for the conflicted grammar.

## Assignment archive

The image requests a ZIP named `Name_btech_roll_Assignment1`. The student's name and roll number were not provided, so use that naming pattern with the actual details when archiving these files.
