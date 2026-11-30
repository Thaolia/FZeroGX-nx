# Port probe — fzero-gx-decomp `62b2be4de`

3898 C files (asm units excluded). Counts are clang diagnostics; a file with a fatal error stops early, so later errors in it are hidden.
Not probed, replaced by the port: `dol/os/OSLink.c` (`src/platform/os/os_module.c`).

## ppc32 (`powerpc-none-eabi`)

Files without errors: **3790/3898**

| Kind | clean / files |
|---|---|
| collapsed | 209 / 279 |
| data | 3428 / 3429 |
| tu_split | 93 / 117 |
| tu_whole | 39 / 41 |
| unit | 21 / 32 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 594 | 577 | 97 |
| inline_asm | 306 | 306 | 26 |
| conflicting_decl | 87 | 87 | 22 |
| missing_header | 1 | 1 | 1 |
| type_mismatch | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 24339 |
| type_mismatch | 40 |
| other | 1 |
| ptr_width | 1 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 959 | 879 | 765 |
| main_rel | 2589 | 2576 | 116 |
| movie_module | 145 | 135 | 80 |
| customize | 77 | 74 | 15 |
| option | 2 | 1 | 12 |
| interview | 13 | 12 | 1 |
| car_colchg | 1 | 1 | 0 |
| movie | 1 | 1 | 0 |
| pilotpoint | 1 | 1 | 0 |
| profile | 26 | 26 | 0 |
| replay | 1 | 1 | 0 |
| sample | 1 | 1 | 0 |
| sel | 17 | 17 | 0 |
| story | 2 | 2 | 0 |
| title | 62 | 62 | 0 |
| winning | 1 | 1 | 0 |

Most frequent uncategorised errors:

- 155 × `use of undeclared identifier '…'`
- 100 × `expected identifier or '…'`
- 83 × `expected '…' after top level declarator`
- 67 × `assignment to cast is illegal, lvalue casts are not supported`
- 36 × `expected '…', '…', '…', or '…'`
- 35 × `static declaration of '…' follows non-static declaration`
- 33 × `member reference base type '…' (aka '…') is not a structure or union`
- 23 × `use of undeclared identifier '…'; did you mean '…'?`
- 17 × `expected expression`
- 17 × `typedef redefinition with different types ('…' vs '…')`
- 12 × `member reference base type '…' is not a structure or union`
- 8 × `no member named '…' in '…'`

## a64 (`aarch64-none-elf`)

Files without errors: **3790/3898**

| Kind | clean / files |
|---|---|
| collapsed | 209 / 279 |
| data | 3428 / 3429 |
| tu_split | 93 / 117 |
| tu_whole | 39 / 41 |
| unit | 21 / 32 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 594 | 577 | 97 |
| inline_asm | 306 | 306 | 26 |
| conflicting_decl | 87 | 87 | 22 |
| missing_header | 1 | 1 | 1 |
| type_mismatch | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 24339 |
| type_mismatch | 40 |
| ptr_int_cast | 18 |
| other | 1 |
| ptr_width | 1 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 959 | 879 | 765 |
| main_rel | 2589 | 2576 | 116 |
| movie_module | 145 | 135 | 80 |
| customize | 77 | 74 | 15 |
| option | 2 | 1 | 12 |
| interview | 13 | 12 | 1 |
| car_colchg | 1 | 1 | 0 |
| movie | 1 | 1 | 0 |
| pilotpoint | 1 | 1 | 0 |
| profile | 26 | 26 | 0 |
| replay | 1 | 1 | 0 |
| sample | 1 | 1 | 0 |
| sel | 17 | 17 | 0 |
| story | 2 | 2 | 0 |
| title | 62 | 62 | 0 |
| winning | 1 | 1 | 0 |

Most frequent uncategorised errors:

- 155 × `use of undeclared identifier '…'`
- 100 × `expected identifier or '…'`
- 83 × `expected '…' after top level declarator`
- 67 × `assignment to cast is illegal, lvalue casts are not supported`
- 36 × `expected '…', '…', '…', or '…'`
- 35 × `static declaration of '…' follows non-static declaration`
- 33 × `member reference base type '…' (aka '…') is not a structure or union`
- 23 × `use of undeclared identifier '…'; did you mean '…'?`
- 17 × `expected expression`
- 17 × `typedef redefinition with different types ('…' vs '…')`
- 12 × `member reference base type '…' is not a structure or union`
- 8 × `no member named '…' in '…'`

## Source constructs a platform layer must replace

| Construct | occurrences | files |
|---|---|---|
| asm_block | 152 | 27 |
| hw_literal | 40 | 15 |
| paired_single | 384 | 6 |
| mwcc_intrinsic | 795 | 124 |
| declspec_section | 14183 | 3495 |
| pragma | 24350 | 3002 |
