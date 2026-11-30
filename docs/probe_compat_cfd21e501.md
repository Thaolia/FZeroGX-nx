# Port probe with src/compat — fzero-gx-decomp `cfd21e501`

3899 C files (asm units excluded). Counts are clang diagnostics; a file with a fatal error stops early, so later errors in it are hidden.

## a64 (`aarch64-none-elf`)

Files without errors: **3769/3899**

| Kind | clean / files |
|---|---|
| collapsed | 199 / 279 |
| data | 3428 / 3429 |
| tu_split | 87 / 117 |
| tu_whole | 37 / 41 |
| unit | 18 / 33 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 628 | 611 | 110 |
| inline_asm | 306 | 306 | 26 |
| implicit_function | 136 | 136 | 33 |
| conflicting_decl | 89 | 89 | 23 |
| mwcc_intrinsic | 77 | 77 | 23 |
| missing_header | 1 | 1 | 1 |
| type_mismatch | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 24339 |
| ptr_int_cast | 237 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 960 | 866 | 993 |
| main_rel | 2589 | 2572 | 125 |
| movie_module | 145 | 135 | 81 |
| customize | 77 | 72 | 19 |
| option | 2 | 1 | 12 |
| profile | 26 | 25 | 6 |
| interview | 13 | 12 | 1 |
| title | 62 | 61 | 1 |
| car_colchg | 1 | 1 | 0 |
| movie | 1 | 1 | 0 |
| pilotpoint | 1 | 1 | 0 |
| replay | 1 | 1 | 0 |
| sel | 17 | 17 | 0 |
| sample | 1 | 1 | 0 |
| story | 2 | 2 | 0 |
| winning | 1 | 1 | 0 |

Most frequent uncategorised errors:

- 155 × `use of undeclared identifier '…'`
- 102 × `expected identifier or '…'`
- 85 × `expected '…' after top level declarator`
- 69 × `assignment to cast is illegal, lvalue casts are not supported`
- 36 × `expected '…', '…', '…', or '…'`
- 35 × `static declaration of '…' follows non-static declaration`
- 33 × `member reference base type '…' (aka '…') is not a structure or union`
- 23 × `use of undeclared identifier '…'; did you mean '…'?`
- 21 × `initializer element is not a compile-time constant`
- 17 × `expected expression`
- 17 × `typedef redefinition with different types ('…' vs '…')`
- 12 × `member reference base type '…' is not a structure or union`

## Source constructs a platform layer must replace

| Construct | occurrences | files |
|---|---|---|
| asm_block | 152 | 27 |
| hw_literal | 40 | 15 |
| paired_single | 384 | 6 |
| mwcc_intrinsic | 795 | 124 |
| declspec_section | 14183 | 3495 |
| pragma | 24350 | 3002 |
