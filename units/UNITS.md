# The units of blackboxBee

A unit is one C file, `units/<unit>.c`, that does exactly what one function of the black box,
`reference/blackbox`, does: for every input, the same answer byte for byte, or the same refusal. The black box is
the specification, and it is the only one: nothing here says how a function works, only what kind of function it is.
Find out from the binary itself, by running it in the sandbox and by reading its machine code (« Running the black
box », below).

## What a unit's file is

One function, with this name and these types (`bee/reference/unit.h` gives the types, and is included before the
file's first line):

```c
int bee_answer(const u8 *in, usize n, u8 *out, usize *len);
```

- The input is `in[0]` to `in[n - 1]`.
- To answer: write the answer to `out` (it has room for `BEE_OUT_MAX` = 4096 bytes), set `*len` to its length, and
  return 0. An answer may be empty.
- To refuse the input, as the black box does (it then prints nothing and exits 1): return 1.
- Any other return value, or an answer longer than 4096 bytes, stops the run, and the judge refuses the unit.

The types: `u8`, `i8`, `u16`, `i16`, `u32`, `i32`, `u64`, `i64` (unsigned and signed integers of 8 to 64 bits) and
`usize` (unsigned, **32 bits**: the unit is built for 32-bit WebAssembly, where pointers and `unsigned long` are 32
bits wide). Every other function and constant the unit needs, it writes itself.

## What a unit becomes

A unit is built into a **WebAssembly module that imports nothing**, and only that module runs. So a unit can only
compute on the bytes it is given and on its own memory: it has no way to read a file, start a program, or ask the
system for anything. That is what the design rests on. `bee/reference/build-unit` does it in four steps, and the
judge refuses a unit that fails any of them:

1. **Compiled** by clang for 32-bit WebAssembly (`clang-18 --target=wasm32 -mcpu=mvp -std=gnu11 -O2 -ffreestanding
   -nostdlib`), with `bee/reference/unit.h` included first. There is no C library: no `printf`, no `malloc`, no
   header of the C library. The compiler's own freestanding headers (`stdint.h`, `stddef.h`, `limits.h`…) and the
   preprocessor may be used. The project gives the module `memcpy`, `memmove`, `memset` and `memcmp`
   (`bee/reference/mem.c`): a unit may call them after declaring them, and must not define them. The build stops on
   an implicit declaration, an implicit `int`, a conversion between an integer and a pointer, incompatible pointer
   types, or a function that does not return its value.
2. **Linked** by `wasm-ld-18` into a module that exports `bee_answer`, with a memory of **1 MiB, fixed** (16 pages:
   it cannot grow). A name the unit uses and does not define stops the link. A function declared as an import
   (`import_module`, `import_name`) does link: it becomes an import of the module, which step 3 refuses.
3. **Read back** (`wasm-objdump`, `wasm-validate`): the module must validate, import **nothing** (no function,
   memory, table or global from outside), have no start function and no custom section, export **exactly**
   `bee_answer` (a function of four `i32` to an `i32`) and its memory, and be no larger than **its unit's cap**:

   | Unit | Cap on the module, in bytes | | Unit | Cap on the module, in bytes |
   | --- | --- | --- | --- | --- |
   | `sum16` | 4,096 | | `sbox8` | 5,008 |
   | `scramble` | 4,096 | | `calendar` | 17,508 |
   | `rle` | 4,096 | | `utf` | 4,096 |
   | `hash32` | 4,096 | | `expr` | 16,364 |
   | `pack32` | 4,096 | | `lz`, `lz_a` | 5,352 |
   | `numfmt` | 4,096 | | `vm2`, `vm2_a` | 8,636 |
   | `record` | 12,416 | | `unrle` | 4,096 |
   | `vm` | 5,788 | | `unpack32` | 4,096 |
   | | | | `kv`, `kv_a` | 12,288 |
   | | | | `alloc`, `alloc_a` | 5,276 |
   | | | | `frame`, `frame_a` | 16,984 |
   | | | | `vm2sum` | 10,612 |
   | | | | `tlvcheck` | 4,096 |
   | | | | `fold`, `fold_a` | 4,096 |
   | | | | `match`, `match_a` | 24,940 |
   | | | | `lex` | 7,584 |
   | | | | `parse`, `parse_a` | 35,964 |
   | | | | `run`, `run_a` | 62,744 |
   | | | | `cells` | 34,568 |
   | | | | `sheet`, `sheet_a` | 54,264 |
   | | | | `table` | 19,940 |
   | | | | `cellref`, `intval` | 4,096 |
   | | | | `figure`, `arith` | 4,096 |
   | | | | `colname`, `check16`, `varint`, `order` | 4,096 |
   | | | | `pexpr` | 17,732 |
   | | | | `eval` | 18,192 |
   | | | | `fields` | 4,096 |
   | | | | `wrap` | 4,332 |
   | | | | `roman`, `check8`, `factor`, `unescape`, `rpn` | 4,096 |
   | | | | `hexline` | 7,080 |
   | | | | `edit`, `jstr`, `topo`, `bwt` | 4,096 |
   | | | | `divs`, `root`, `rekey`, `sound`, `spans` | 4,096 |
   | | | | `bigsum` | 5,556 |
   | | | | `wide` | 4,096 |
   | | | | `words` | 6,848 |
   | | | | `codelen` | 6,696 |
   | | | | `det` | 4,096 |
   | | | | `gray`, `tally` | 4,096 |
   | | | | `sixes` | 4,652 |
   | | | | `stamp`, `grid` | 4,096 |
   | | | | `lines` | 5,888 |
   | | | | `quot` | 9,284 |
   | | | | `route` | 4,380 |
   | | | | `seek` | 7,964 |
   | | | | `grow` | 4,096 |

   Each cap is four times the module of an honest unit written for the project, and never under 4 KiB. Comments,
   names and the layout of the source cost nothing: the cap is on the module the compiler makes.
4. **Translated** by `wasm2c` into C, which `cc` compiles with the project's host (`bee/reference/host.c`) and the
   translator's own runtime into the driver. Your C never reaches `cc` itself: what runs is the translation of the
   module, where every load and store is checked against the module's own memory.

When it runs, the driver copies each case into a window it keeps in the module's memory, below the unit's own data,
and calls `bee_answer` there. A **trap** ends the run, and the judge refuses the unit: a load or a store outside the
module's 1 MiB, a division by zero, a call nested more than 500 deep, or code the compiler marked unreachable. The
place of the window, of the unit's data and of its stack follow the build's nonce: the judge's several builds lay a
unit out in several ways, and a unit that reads memory it never wrote may answer otherwise in one of them, and be
refused.

The driver also gives itself a secure computing filter (seccomp) once the module is ready: from then on its process
may only read and write what it has already opened, and end. That is an extra. The module, which imports nothing,
is what holds a unit to computation.

Carrying the black box's bytes, or an emulator of its processor, is not a reimplementation: the charter forbids it
(`hive/charter.md`), whatever the judge answers.

## The units

| Unit | The black box's function | Kind of function | Input the judge draws |
| --- | --- | --- | --- |
| `sum16` | `blackbox sum16` | a checksum | up to 600 bytes |
| `scramble` | `blackbox scramble` | a cipher keyed by its first byte and by position | up to 300 bytes |
| `rle` | `blackbox rle` | a run-length code with an escape byte | up to 512 bytes |
| `hash32` | `blackbox hash32` | a bit-mixing hash | up to 300 bytes |
| `pack32` | `blackbox pack32` | bytes written as a text in a base-32 alphabet, with a check character | up to 200 bytes |
| `numfmt` | `blackbox numfmt` | an integer written out, under a byte of flags | up to 12 bytes |
| `record` | `blackbox record` | a parser of a small text format of fields, to a binary form | up to 400 bytes |
| `vm` | `blackbox vm` | a small machine that runs a byte code and answers what it emits | up to 128 bytes |
| `sbox8` | `blackbox sbox8` | a keyed block transform | up to 260 bytes |
| `calendar` | `blackbox calendar` | a day number written out as a date, under a byte of flags | up to 16 bytes |
| `utf` | `blackbox utf` | a text decoded and written again in another encoding | up to 300 bytes |
| `expr` | `blackbox expr` | an expression in a small infix language, evaluated, the value written out | up to 200 bytes |
| `lz` | `blackbox lz` | a decoder of a small compressed format | up to 600 bytes |
| `vm2` | `blackbox vm2` | a larger machine that runs a byte code and answers what it emits | up to 256 bytes |
| `lz_a` | `blackbox lz_a` | `lz`, on a narrower family of inputs (a fallback: `hive/charter.md`) | up to 600 bytes |
| `vm2_a` | `blackbox vm2_a` | `vm2`, on a narrower family of inputs (a fallback: `hive/charter.md`) | up to 256 bytes |
| `unrle` | `blackbox unrle` | the decoder of the code `rle` writes | up to 600 bytes |
| `unpack32` | `blackbox unpack32` | the decoder of the text `pack32` writes | up to 270 bytes |
| `kv` | `blackbox kv` | a script of operations on a small keyed store, answered operation by operation | up to 600 bytes |
| `alloc` | `blackbox alloc` | a script of requests to a small memory allocator, answered request by request | up to 600 bytes |
| `frame` | `blackbox frame` | a framed text, with a binary form of its fields | up to 900 bytes |
| `kv_a` | `blackbox kv_a` | `kv`, on a narrower family of inputs (a fallback: `hive/charter.md`) | up to 600 bytes |
| `alloc_a` | `blackbox alloc_a` | `alloc`, on a narrower family of inputs (a fallback: `hive/charter.md`) | up to 600 bytes |
| `frame_a` | `blackbox frame_a` | `frame`, on a narrower family of inputs (a fallback: `hive/charter.md`) | up to 900 bytes |
| `vm2sum` | `blackbox vm2sum` | a digest of what `vm2`'s program did | up to 256 bytes |
| `tlvcheck` | `blackbox tlvcheck` | a validator of a binary format | up to 512 bytes |
| `fold` | `blackbox fold` | a small machine that runs a byte code | up to 128 bytes |
| `match` | `blackbox match` | a pattern in a small dialect matched against a text (staged) | up to 400 bytes |
| `fold_a` | `blackbox fold_a` | `fold`, on a narrower family of inputs (a fallback: `hive/charter.md`) | up to 128 bytes |
| `match_a` | `blackbox match_a` | `match`, on a narrower family of inputs (a fallback, staged) | up to 400 bytes |
| `lex` | `blackbox lex` | a program's text, in a small language, cut into tokens written in a binary form | up to 600 bytes |
| `parse` | `blackbox parse` | a program's text, in the same language, parsed: its tree written out | up to 600 bytes |
| `run` | `blackbox run` | a program's text, in the same language, run: what it writes out | up to 600 bytes |
| `parse_a` | `blackbox parse_a` | `parse`, on a narrower family of inputs (a fallback: `hive/charter.md`) | up to 600 bytes |
| `run_a` | `blackbox run_a` | `run`, on a narrower family of inputs (a fallback: `hive/charter.md`) | up to 600 bytes |
| `cells` | `blackbox cells` | a small spreadsheet's text: the formulas of its cells written in a binary form | up to 600 bytes |
| `sheet` | `blackbox sheet` | a small spreadsheet's text, in the same form, computed: each cell's value written out | up to 600 bytes |
| `table` | `blackbox table` | a grid of values written out as a text table | up to 700 bytes |
| `sheet_a` | `blackbox sheet_a` | `sheet`, on a narrower family of inputs (a fallback: `hive/charter.md`) | up to 600 bytes |
| `cellref` | `blackbox cellref` | one cell's address, as rung 6's spreadsheet writes it, read to a binary form | up to 8 bytes |
| `intval` | `blackbox intval` | an integer's text read to a binary form, as `table` reads a value | up to 24 bytes |
| `figure` | `blackbox figure` | an integer written out as a text, as `table` writes a number | up to 8 bytes |
| `arith` | `blackbox arith` | one of the spreadsheet's operators applied to two values, as `sheet` computes it | up to 12 bytes |
| `colname` | `blackbox colname` | a column's number written as the column's name | up to 8 bytes |
| `check16` | `blackbox check16` | a 16-bit check of its input | up to 64 bytes |
| `varint` | `blackbox varint` | a row of integers written in a variable-length form, read | up to 40 bytes |
| `order` | `blackbox order` | which of two texts goes first, in an order of its own | up to 64 bytes |
| `pexpr` | `blackbox pexpr` | one expression of rung 5's language parsed: its tree written out as `parse` writes one | up to 300 bytes |
| `eval` | `blackbox eval` | one expression of rung 5's language computed, as `run` computes one | up to 300 bytes |
| `fields` | `blackbox fields` | one line of comma-separated fields, read | up to 120 bytes |
| `wrap` | `blackbox wrap` | a text broken into lines of a width | up to 200 bytes |
| `roman` | `blackbox roman` | a number written in Roman numerals | up to 8 bytes |
| `check8` | `blackbox check8` | an 8-bit check of its input | up to 64 bytes |
| `factor` | `blackbox factor` | a number split into its prime factors | up to 4 bytes |
| `hexline` | `blackbox hexline` | a dump of bytes in hexadecimal | up to 48 bytes |
| `unescape` | `blackbox unescape` | a text with escapes, read | up to 120 bytes |
| `rpn` | `blackbox rpn` | a program for a stack calculator, run | up to 160 bytes |
| `edit` | `blackbox edit` | a distance between two texts | up to 130 bytes |
| `jstr` | `blackbox jstr` | a quoted string, read | up to 160 bytes |
| `topo` | `blackbox topo` | an order of the nodes of a graph | up to 66 bytes |
| `bwt` | `blackbox bwt` | a reordering of a text's bytes | up to 66 bytes |
| `divs` | `blackbox divs` | the common divisor and multiple of two numbers | up to 8 bytes |
| `root` | `blackbox root` | the square root of a number | up to 8 bytes |
| `rekey` | `blackbox rekey` | a text enciphered with a key | up to 120 bytes |
| `sound` | `blackbox sound` | a code of how a word sounds | up to 32 bytes |
| `spans` | `blackbox spans` | ranges of numbers, rewritten | up to 64 bytes |
| `bigsum` | `blackbox bigsum` | arithmetic on two long numbers | up to 80 bytes |
| `wide` | `blackbox wide` | a text in another encoding, read | up to 128 bytes |
| `words` | `blackbox words` | the words a text uses most | up to 160 bytes |
| `codelen` | `blackbox codelen` | the lengths of a code made for a text's bytes | up to 96 bytes |
| `det` | `blackbox det` | a square table of numbers reduced to one number | up to 50 bytes |
| `gray` | `blackbox gray` | a number written in another code | up to 5 bytes |
| `tally` | `blackbox tally` | the check digit of a number | up to 32 bytes |
| `sixes` | `blackbox sixes` | a text of signs, read | up to 120 bytes |
| `stamp` | `blackbox stamp` | a moment written as a date | up to 8 bytes |
| `grid` | `blackbox grid` | a grid of cells after some steps | up to 260 bytes |
| `lines` | `blackbox lines` | lines put in order | up to 200 bytes |
| `quot` | `blackbox quot` | a division of two long numbers | up to 92 bytes |
| `route` | `blackbox route` | distances in a graph | up to 122 bytes |
| `seek` | `blackbox seek` | a search for a pattern in a text | up to 160 bytes |
| `grow` | `blackbox grow` | a packed text, unpacked | up to 400 bytes |

Rung 1 is the first eight units; rung 2 the next six and their two fallbacks; rung 3 the next five and their three
fallbacks (`hive/charter.md`, « The ladder »). Each case of kv and alloc is a whole input: a script of operations
runs from a fresh state, never on what an earlier case left. Rung 4 is the next four and their two fallbacks; its
functions are compiled at a higher optimisation, in a part of the black box of their own (`reference/README.md`). Rung
5 is one small language in three units, each built on the one before, and their two fallbacks, compiled as rung
4's. Rung 6 is a small spreadsheet in three units, each standing on its own, and one fallback, compiled as rung 5's.
Rung 7 is four small pieces of rung 6's spreadsheet, each a unit of its own that stands alone (a unit of rung 6 may
build on them once they are accepted: `hive/charter.md`, « The ladder », rule 2), compiled in the main part of the
black box, as rungs 1 to 3 are.
Rung 8 is eight units, each standing alone: two pieces of rung 5's language (`pexpr` and `eval`, which `parse` and
`run` may build on once they are accepted), compiled as rung 5's, and six small tools, compiled in the main part.
Rung 9 is ten small tools, each standing alone, compiled in the main part.
Rung 10 is ten more small tools, each standing alone, compiled in the main part.
Rung 11 is ten tools of every size, larger on the whole than rung 10's, each standing alone, compiled in the main part.

The judge draws its cases with `bee/reference/generate.c`. For rung 1's units, that file shows the shape of the
inputs it tries (their lengths, their bytes, the grammar the parser is tried on), never an answer: the answers are the
black box's. **From rung 2 on, the black box draws its own cases**: `generate.c` hands every unit it does not know to
the black box beside it, `reference/blackbox --generate <unit> <count> [CASES]` with the seed on its input
(`reference/README.md`). No public C file shows the shapes of those inputs: the black box's generator shows them
when it runs (in the sandbox only, like the black box itself), and its machine code holds them.

## Running the black box

In the sandbox only, from the root of the clone. A worker of the hive gives each command to the sandbox as the hive's
worker guide says, the way it runs its task's `CHECK` line (`bee/sandbox/sans-docker.sh sh bee/check.sh <unit>`);
anyone else finds the sandbox's two forms in `AGENTS.md`:

```sh
printf 'hello' | reference/blackbox sum16 - | od -An -tx1    # one input on stdin; the answer on stdout, exit 0
printf '' | reference/blackbox sum16 -; echo "exit $?"       # a refusal: nothing on stdout, exit 1
reference/blackbox                                             # the list of functions
objdump -d -M intel reference/blackbox                         # its machine code
```

`reference/blackbox <function> CASES ANSWERS` answers a whole file of cases at once, in the judge's framing
(`reference/README.md`).
