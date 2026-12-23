#!/usr/bin/env python3
"""LL(1) parser with FIRST/FOLLOW, table construction, and complete parse traces.

Input symbols are whitespace-separated. Use @ for epsilon in productions.
"""
from collections import defaultdict
from pathlib import Path
import sys

EPSILON = "@"
END = "$"


def read_problem(path):
    """Read the documented, line-oriented grammar and test-case format."""
    lines = [line.strip() for line in Path(path).read_text(encoding="utf-8").splitlines()]
    lines = [line for line in lines if line and not line.startswith("#")]
    if len(lines) < 3:
        raise ValueError("Input needs a start symbol, production count, and test-case count.")
    start = lines[0]
    n = int(lines[1])
    if len(lines) < 2 + n + 1:
        raise ValueError("Input ends before all productions and test-case count are provided.")
    raw = lines[2:2 + n]
    count = int(lines[2 + n])
    if len(lines) != 3 + n + count:
        raise ValueError(f"Expected {count} test-case lines after the production count.")
    productions = []
    for number, line in enumerate(raw, 1):
        if "->" not in line:
            raise ValueError(f"Production {number} must contain '->'.")
        lhs, rhs = (part.strip() for part in line.split("->", 1))
        if not lhs or not rhs:
            raise ValueError(f"Production {number} has an empty side.")
        for alternative in rhs.split("|"):
            symbols = tuple(alternative.strip().split())
            if not symbols:
                symbols = (EPSILON,)
            if EPSILON in symbols and symbols != (EPSILON,):
                raise ValueError(f"Epsilon must be the entire alternative (production {number}).")
            productions.append((lhs, symbols))
    tests = [tuple(line.split()) for line in lines[3 + n:]]
    nonterminals = {lhs for lhs, _ in productions}
    if start not in nonterminals:
        raise ValueError(f"Start symbol {start!r} has no production.")
    terminals = {s for _, rhs in productions for s in rhs if s not in nonterminals and s != EPSILON}
    return start, productions, tests, nonterminals, terminals


def first_of_sequence(sequence, first, nonterminals):
    """Return FIRST(sequence), propagating epsilon across nullable symbols."""
    if not sequence or sequence == (EPSILON,):
        return {EPSILON}
    result = set()
    for symbol in sequence:
        if symbol == EPSILON:
            result.add(EPSILON)
            break
        symbol_first = first[symbol] if symbol in nonterminals else {symbol}
        result.update(symbol_first - {EPSILON})
        if EPSILON not in symbol_first:
            break
    else:
        result.add(EPSILON)
    return result


def compute_first(productions, nonterminals):
    """Fixed-point FIRST computation: repeat until no set grows."""
    first = {nt: set() for nt in nonterminals}
    changed = True
    while changed:
        changed = False
        for lhs, rhs in productions:
            before = len(first[lhs])
            first[lhs].update(first_of_sequence(rhs, first, nonterminals))
            changed |= len(first[lhs]) != before
    return first


def compute_follow(start, productions, nonterminals, first):
    """Fixed-point FOLLOW computation using FIRST of each production suffix."""
    follow = {nt: set() for nt in nonterminals}
    follow[start].add(END)
    changed = True
    while changed:
        changed = False
        for lhs, rhs in productions:
            for i, symbol in enumerate(rhs):
                if symbol not in nonterminals:
                    continue
                suffix_first = first_of_sequence(rhs[i + 1:], first, nonterminals)
                before = len(follow[symbol])
                follow[symbol].update(suffix_first - {EPSILON})
                if EPSILON in suffix_first:
                    follow[symbol].update(follow[lhs])
                changed |= len(follow[symbol]) != before
    return follow


def build_table(productions, nonterminals, first, follow):
    """Place each production under FIRST(rhs), plus FOLLOW(lhs) if nullable."""
    table = defaultdict(dict)
    conflicts = []
    for lhs, rhs in productions:
        lookaheads = first_of_sequence(rhs, first, nonterminals) - {EPSILON}
        if EPSILON in first_of_sequence(rhs, first, nonterminals):
            lookaheads |= follow[lhs]
        for terminal in lookaheads:
            if terminal in table[lhs]:
                conflicts.append((lhs, terminal, table[lhs][terminal], rhs))
            else:
                table[lhs][terminal] = rhs
    return table, conflicts


def parse_one(test, start, table, terminals, nonterminals):
    """Predictive stack simulation; return acceptance and all configuration rows."""
    unknown = sorted(set(test) - terminals)
    if unknown:
        return False, [("—", " ".join(test) + " $", f"REJECT: unknown terminal(s): {', '.join(unknown)}")]
    tokens = list(test) + [END]
    stack = [END, start]
    rows = []
    limit = max(100, 20 * (len(tokens) + 1))
    for _ in range(limit):
        top, lookahead = stack[-1], tokens[0]
        shown_stack = " ".join(reversed(stack))
        remaining = " ".join(tokens)
        if top == END and lookahead == END:
            rows.append((shown_stack, remaining, "ACCEPT: both stack and input reached $"))
            return True, rows
        if top not in nonterminals:
            if top == lookahead:
                rows.append((shown_stack, remaining, f"Match {top}; pop stack and advance input"))
                stack.pop(); tokens.pop(0)
            else:
                rows.append((shown_stack, remaining, f"REJECT: terminal {top!r} does not match {lookahead!r}"))
                return False, rows
        elif lookahead not in table[top]:
            rows.append((shown_stack, remaining, f"REJECT: M[{top}, {lookahead}] is empty"))
            return False, rows
        else:
            rhs = table[top][lookahead]
            label = " ".join(rhs)
            stack.pop()
            if rhs != (EPSILON,):
                stack.extend(reversed(rhs))
            rows.append((shown_stack, remaining, f"Use {top} -> {label}"))
    rows.append((" ".join(reversed(stack)), " ".join(tokens), "REJECT: safety limit reached (possible non-progressing grammar)"))
    return False, rows


def render(start, productions, tests, nonterminals, terminals, first, follow, table, conflicts):
    """Render machine-readable plain-text output with every test's trace."""
    out = ["LL(1) PARSER — DETAILED OUTPUT", "=" * 32, f"Start symbol: {start}", "",
           "PRODUCTIONS (numbered in input order)"]
    out += [f"  {i}. {lhs} -> {' '.join(rhs)}" for i, (lhs, rhs) in enumerate(productions, 1)]
    out += ["", "FIRST SETS"]
    out += [f"  FIRST({nt}) = {{ {', '.join(sorted(first[nt]))} }}" for nt in sorted(nonterminals)]
    out += ["", "FOLLOW SETS"]
    out += [f"  FOLLOW({nt}) = {{ {', '.join(sorted(follow[nt]))} }}" for nt in sorted(nonterminals)]
    out += ["", "PREDICTIVE PARSING TABLE", "  Rows are nonterminals; columns are terminals and $. Empty cells are shown as —.",
            "  " + " | ".join(["NT"] + sorted(terminals | {END}))]
    for nt in sorted(nonterminals):
        out.append("  " + " | ".join([nt] + [f"{nt} -> {' '.join(table[nt][t])}" if t in table[nt] else "—" for t in sorted(terminals | {END})]))
    out += ["", "GRAMMAR CHECK"]
    if conflicts:
        out.append("  NOT LL(1): conflicting table entries:")
        out += [f"  M[{nt}, {t}] receives both {a} and {b}" for nt, t, a, b in conflicts]
    else:
        out.append("  No table conflicts; grammar is LL(1) for this table construction.")
    out += ["", "PARSING TRACES"]
    for index, test in enumerate(tests, 1):
        out += ["", f"Test {index}: {' '.join(test) if test else '(empty string)'}"]
        if conflicts:
            out.append("  REJECTED: cannot parse with a deterministic LL(1) table because the grammar has conflicts.")
            continue
        accepted, rows = parse_one(test, start, table, terminals, nonterminals)
        out.append("  Step | Stack (top at right) | Remaining input | Action")
        out.append("  " + "-" * 84)
        for step, (stack, remaining, action) in enumerate(rows, 1):
            out.append(f"  {step:>4} | {stack:<25} | {remaining:<20} | {action}")
        out.append(f"  RESULT: {'ACCEPTED' if accepted else 'REJECTED'}")
    return "\n".join(out) + "\n"


def main():
    """CLI entry point: input path then optional output path (default output.txt)."""
    if len(sys.argv) not in (2, 3):
        print("Usage: python3 parser.py INPUT_FILE [OUTPUT_FILE]", file=sys.stderr)
        return 2
    output_path = sys.argv[2] if len(sys.argv) == 3 else "output.txt"
    try:
        start, productions, tests, nts, terminals = read_problem(sys.argv[1])
        first = compute_first(productions, nts)
        follow = compute_follow(start, productions, nts, first)
        table, conflicts = build_table(productions, nts, first, follow)
        result = render(start, productions, tests, nts, terminals, first, follow, table, conflicts)
        Path(output_path).write_text(result, encoding="utf-8")
        print(f"Wrote detailed parser output to {output_path}")
        return 0
    except (OSError, ValueError) as error:
        print(f"Input error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
