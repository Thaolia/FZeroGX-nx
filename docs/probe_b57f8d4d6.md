# Port probe — fzero-gx-decomp `b57f8d4d6`

3898 C files (asm units excluded). Counts are clang diagnostics; a file with a fatal error stops early, so later errors in it are hidden.
Not probed, replaced by the port: `dol/os/OSLink.c` (`src/platform/os/os_module.c`).

## ppc32 (`powerpc-none-eabi`)

Files without errors: **3878/3898**

| Kind | clean / files |
|---|---|
| collapsed | 266 / 279 |
| data | 3427 / 3429 |
| tu_split | 115 / 117 |
| tu_whole | 41 / 41 |
| unit | 29 / 32 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 44 | 44 | 16 |
| inline_asm | 6 | 6 | 1 |
| negative_array | 5 | 5 | 2 |
| missing_header | 1 | 1 | 1 |
| layout_check | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 24105 |
| type_mismatch | 2 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 959 | 942 | 51 |
| movie_module | 145 | 143 | 5 |
| main_rel | 2589 | 2588 | 1 |
| car_colchg | 1 | 1 | 0 |
| customize | 77 | 77 | 0 |
| interview | 13 | 13 | 0 |
| movie | 1 | 1 | 0 |
| option | 2 | 2 | 0 |
| pilotpoint | 1 | 1 | 0 |
| profile | 26 | 26 | 0 |
| replay | 1 | 1 | 0 |
| sample | 1 | 1 | 0 |
| sel | 17 | 17 | 0 |
| story | 2 | 2 | 0 |
| title | 62 | 62 | 0 |
| winning | 1 | 1 | 0 |

Most frequent uncategorised errors:

- 15 × `expected '…' after top level declarator`
- 15 × `expected identifier or '…'`
- 5 × `expected '…', '…', '…', or '…'`
- 4 × `static declaration of '…' follows non-static declaration`
- 3 × `use of undeclared identifier '…'`
- 2 × `assignment to cast is illegal, lvalue casts are not supported`

## a64 (`aarch64-none-elf`)

Files without errors: **3881/3898**

| Kind | clean / files |
|---|---|
| collapsed | 266 / 279 |
| data | 3428 / 3429 |
| tu_split | 117 / 117 |
| tu_whole | 41 / 41 |
| unit | 29 / 32 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 44 | 44 | 16 |
| inline_asm | 6 | 6 | 1 |
| missing_header | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 24105 |
| type_mismatch | 1 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 959 | 942 | 51 |
| car_colchg | 1 | 1 | 0 |
| customize | 77 | 77 | 0 |
| interview | 13 | 13 | 0 |
| main_rel | 2589 | 2589 | 0 |
| movie | 1 | 1 | 0 |
| movie_module | 145 | 145 | 0 |
| option | 2 | 2 | 0 |
| pilotpoint | 1 | 1 | 0 |
| profile | 26 | 26 | 0 |
| replay | 1 | 1 | 0 |
| sample | 1 | 1 | 0 |
| sel | 17 | 17 | 0 |
| story | 2 | 2 | 0 |
| title | 62 | 62 | 0 |
| winning | 1 | 1 | 0 |

Most frequent uncategorised errors:

- 15 × `expected '…' after top level declarator`
- 15 × `expected identifier or '…'`
- 5 × `expected '…', '…', '…', or '…'`
- 4 × `static declaration of '…' follows non-static declaration`
- 3 × `use of undeclared identifier '…'`
- 2 × `assignment to cast is illegal, lvalue casts are not supported`

## Source constructs a platform layer must replace

| Construct | occurrences | files |
|---|---|---|
| asm_block | 1971 | 37 |
| hw_literal | 22 | 11 |
| paired_single | 386 | 7 |
| mwcc_intrinsic | 799 | 124 |
| declspec_section | 14209 | 3495 |
| pragma | 24346 | 3002 |
