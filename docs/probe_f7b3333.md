# Port probe — fzero-gx-decomp `f7b3333`

3899 C files (asm units excluded). Counts are clang diagnostics; a file with a fatal error stops early, so later errors in it are hidden.

## ppc32 (`powerpc-none-eabi`)

Files without errors: **3785/3899**

| Kind | clean / files |
|---|---|
| collapsed | 209 / 279 |
| data | 3428 / 3429 |
| tu_split | 90 / 117 |
| tu_whole | 38 / 41 |
| unit | 20 / 33 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 612 | 595 | 102 |
| inline_asm | 306 | 306 | 26 |
| conflicting_decl | 100 | 100 | 24 |
| type_mismatch | 2 | 2 | 2 |
| missing_header | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 24339 |
| ptr_int_cast | 90 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 960 | 878 | 772 |
| main_rel | 2589 | 2573 | 130 |
| movie_module | 145 | 135 | 84 |
| customize | 77 | 73 | 18 |
| option | 2 | 1 | 16 |
| interview | 13 | 12 | 1 |
| car_colchg | 1 | 1 | 0 |
| movie | 1 | 1 | 0 |
| profile | 26 | 26 | 0 |
| pilotpoint | 1 | 1 | 0 |
| sample | 1 | 1 | 0 |
| replay | 1 | 1 | 0 |
| sel | 17 | 17 | 0 |
| title | 62 | 62 | 0 |
| story | 2 | 2 | 0 |
| winning | 1 | 1 | 0 |

Most frequent uncategorised errors:

- 155 × `use of undeclared identifier '…'`
- 108 × `expected identifier or '…'`
- 91 × `expected '…' after top level declarator`
- 69 × `assignment to cast is illegal, lvalue casts are not supported`
- 36 × `expected '…', '…', '…', or '…'`
- 35 × `static declaration of '…' follows non-static declaration`
- 33 × `member reference base type '…' (aka '…') is not a structure or union`
- 23 × `use of undeclared identifier '…'; did you mean '…'?`
- 17 × `expected expression`
- 17 × `typedef redefinition with different types ('…' vs '…')`
- 12 × `member reference base type '…' is not a structure or union`
- 8 × `no member named '…' in '…'`

## a64 (`aarch64-none-elf`)

Files without errors: **3776/3899**

| Kind | clean / files |
|---|---|
| collapsed | 208 / 279 |
| data | 3428 / 3429 |
| tu_split | 83 / 117 |
| tu_whole | 37 / 41 |
| unit | 20 / 33 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 635 | 618 | 112 |
| inline_asm | 306 | 306 | 26 |
| conflicting_decl | 100 | 100 | 24 |
| type_mismatch | 2 | 2 | 2 |
| missing_header | 1 | 1 | 1 |
| negative_array | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 24339 |
| ptr_int_cast | 1467 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 960 | 877 | 774 |
| main_rel | 2589 | 2568 | 141 |
| movie_module | 145 | 135 | 84 |
| customize | 77 | 72 | 22 |
| option | 2 | 1 | 16 |
| profile | 26 | 25 | 6 |
| interview | 13 | 12 | 1 |
| title | 62 | 61 | 1 |
| car_colchg | 1 | 1 | 0 |
| movie | 1 | 1 | 0 |
| pilotpoint | 1 | 1 | 0 |
| replay | 1 | 1 | 0 |
| sample | 1 | 1 | 0 |
| sel | 17 | 17 | 0 |
| story | 2 | 2 | 0 |
| winning | 1 | 1 | 0 |

Most frequent uncategorised errors:

- 155 × `use of undeclared identifier '…'`
- 108 × `expected identifier or '…'`
- 91 × `expected '…' after top level declarator`
- 69 × `assignment to cast is illegal, lvalue casts are not supported`
- 36 × `expected '…', '…', '…', or '…'`
- 35 × `static declaration of '…' follows non-static declaration`
- 33 × `member reference base type '…' (aka '…') is not a structure or union`
- 23 × `initializer element is not a compile-time constant`
- 23 × `use of undeclared identifier '…'; did you mean '…'?`
- 17 × `expected expression`
- 17 × `typedef redefinition with different types ('…' vs '…')`
- 12 × `member reference base type '…' is not a structure or union`

## Source constructs a platform layer must replace

| Construct | occurrences | files |
|---|---|---|
| asm_block | 152 | 27 |
| hw_literal | 43 | 16 |
| paired_single | 384 | 6 |
| mwcc_intrinsic | 795 | 124 |
| declspec_section | 14183 | 3495 |
| pragma | 24350 | 3002 |
