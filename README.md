# fslc - a compiler for FSL

`fslc` is a compiler, written in C, for **FSL** (Finite State Language), a small
language for describing state machines. It reads an FSL program and writes the
files that the `fsm` simulator runs.

Danae Bachenheimer - COMP 2113 Computer Organization, Final Project (Fall 2026)

## Building and running

```
make                      # builds fslc
./fslc turnstile.fsl      # compiles a program
make test                 # runs all the tests
make clean                # removes fslc
```

`./fslc turnstile.fsl` writes four files next to `turnstile.fsl`:

| File | What it holds |
|---|---|
| `turnstile.fsm` | the machine: one transition per line, like `0:c>1` |
| `turnstile.inputs` | the run line, one letter per line |
| `turnstile.map` | what each state number means, like `0 credit=0 locked=true` |
| `turnstile.dot` | the machine as a Graphviz graph (`dot -Tpng turnstile.dot -o turnstile.png` draws it) |

Then run it on the simulator:

```
~/fsm/fsm turnstile.fsm turnstile.inputs
```

If the program has an error, `fslc` prints one message (with the line number when
the error comes from a line) and writes **no** files.

## Example

```
machine turnstile
reg credit : 0..1 = 0
reg locked : bool = true
on c {
  if credit == 1 { locked = false; credit = 0 }
  else { credit = credit + 1 }
}
on p {
  locked = true
}
run "ccp"
assert final locked == true
```

This compiles to a machine with 4 states, and the simulator ends in state 0
(`credit=0 locked=true`).

## The FSL language

| Line | Meaning |
|---|---|
| `machine NAME` | the first line of every program |
| `reg NAME : LOW..HIGH = VALUE` | a number register, like `reg count : 0..3 = 0` |
| `reg NAME : bool = true` | a true/false register |
| `match NAME /PATTERN/` | a read-only register that is true when the whole input so far matches the pattern (letters, `.`, `\|`, `*`, `+`, `?` and parentheses) |
| `on LETTER { statements }` | what happens when LETTER arrives: assignments and `if`/`else` |
| `run "abc" repeat 2 { "de" }` | the input sequence to run (it can continue on the next lines) |
| `assert final EXPRESSION` | checked by simulating the run line |

Expressions use numbers, `true`/`false`, register names, `+ -`, `== != < <= > >=`,
`&& || !` and parentheses. Numbers wrap around inside their range (adding 1 to 3 in a
`0..3` register gives 0). `#` starts a comment.

## My three extensions

**1. The `+=` and `-=` shortcuts**

```
on a { count += 1 }       # the same as count = count + 1
on b { count -= 2 }       # the same as count = count - 2
```

They only work on number registers (using them on a bool register is an error).

**2. `else if`**

```
if n == 0 { grade = 0 }
else if n == 1 { grade = 1 }
else { grade = 2 }
```

Instead of nesting an `if` inside every `else`.

**3. Registers with named values**

```
reg light : {red, yellow, green} = red
on t {
  if light == red { light = green }
  else if light == green { light = yellow }
  else { light = red }
}
```

The `.map` and `.dot` files show `light=green` instead of a number. Each named
register has its own type, so `light = 2`, `light = true`, `light + 1` or using a
value of another register are all errors.

## Example machines

In the `examples/` folder:

| File | What it is | Shows |
|---|---|---|
| `doorlock.fsl` | a keypad door that opens only after the code a, b, c, d (a wrong code sets off the alarm) | match patterns, named values, `else if` |
| `elevator.fsl` | an elevator for floors 0 to 3 that only moves with the doors closed | ranges, `+=` / `-=`, named values |
| `rockpaperscissors.fsl` | a two-player game, first to 2 wins | named values, `else if`, `repeat` |

## Errors and exit codes

`fslc` finds (among others) syntax errors, registers that are not declared or are
declared twice, starting values outside the range, values of the wrong type, handlers
for something that is not one lowercase letter or two handlers for the same letter,
machines that need more than 100 transitions, invalid patterns, an assert with no run
line, and asserts that are false at the end of the run.

| Exit code | Meaning |
|---|---|
| 0 | success: the four files were written |
| 1 | no file given, the file cannot be opened, or it is too long |
| 2 | an error in the FSL program |
| 3 | the machine needs more than 100 transitions |
| 4 | an assert is false at the end of the run |
| 5 | an output file cannot be written |

## Tests

`make test` runs `run_tests.sh`, which runs every program in `tests/`:

- `tests/good/` - correct programs. Each must compile, write files exactly like its
  `.expected` files, and (if the simulator is in `~/fsm`) run on the simulator.
- `tests/bad/` - one program for each kind of error. Each must print exactly the
  message in its `.expected` file, end with the exit code in its `.code` file, and
  write no files.

Each test's name says what it checks, like `register_declared_twice` or
`pattern_missing_paren`.

## How the code works

Everything is in `fslc.c`, in these sections:

1. **Scanner** - reads the text character by character and turns it into tokens
   (words, numbers, symbols, strings, patterns), each with its line number.
2. **Parser** - checks the tokens follow the FSL rules, with one function per kind of
   line (`parseReg`, `parseOn`, `parseRun`, ...). Expressions use **recursive
   descent**: one function per level of operators (`||`, `&&`, comparisons, `+ -`,
   `!`, values), and it also checks the types.
3. **Patterns** - each match pattern becomes a small NFA with **Thompson's
   construction** (also recursive descent). The compiler keeps track of the set of
   pattern-states the input could be in.
4. **Runner** - runs the statements of an `on` block on a list of register values
   (wrap-around, `if`/`else if`/`else`, `+=`, `-=`).
5. **States (BFS)** - a state is one combination of register values plus the
   pattern progress. Starting from the starting values (state 0), it takes the states
   in number order and tries every input letter in alphabetical order. A new
   combination gets the next number. This is **breadth-first search**.
6. **Asserts** - follows the transitions for the run line and checks each assert on
   the final state.
7. **Output** - writes the `.fsm`, `.inputs`, `.map` and `.dot` files (only after
   every check passed, so a program with an error never leaves files behind).

## Limits

At most 100 transitions, 20 registers, 100 named values, 9,999 characters in a
program, 9,999 letters in the run line, 50 asserts, names of up to 63 characters,
and 256 NFA states in total for all patterns.
