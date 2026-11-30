# Port probe — fzero-gx-decomp `046ddbe03`

3898 C files (asm units excluded). Counts are clang diagnostics; a file with a fatal error stops early, so later errors in it are hidden.
Not probed, replaced by the port: `dol/os/OSLink.c` (`src/platform/os/os_module.c`).

## ppc32 (`powerpc-none-eabi`)

Files without errors: **3834/3898**

| Kind | clean / files |
|---|---|
| collapsed | 226 / 279 |
| data | 3428 / 3429 |
| tu_split | 117 / 117 |
| tu_whole | 41 / 41 |
| unit | 22 / 32 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 380 | 373 | 63 |
| inline_asm | 178 | 178 | 17 |
| missing_header | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 24175 |
| type_mismatch | 5 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 959 | 895 | 559 |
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

- 94 × `expected identifier or '…'`
- 91 × `use of undeclared identifier '…'`
- 77 × `expected '…' after top level declarator`
- 67 × `assignment to cast is illegal, lvalue casts are not supported`
- 21 × `static declaration of '…' follows non-static declaration`
- 17 × `expected expression`
- 8 × `expected '…', '…', '…', or '…'`
- 2 × `expected '…'`
- 1 × `'…' and '…' are not pointers to compatible types`
- 1 × `use of undeclared identifier '…'; did you mean '…'?`
- 1 × `unexpected type name '…': expected expression`

## a64 (`aarch64-none-elf`)

Files without errors: **3834/3898**

| Kind | clean / files |
|---|---|
| collapsed | 226 / 279 |
| data | 3428 / 3429 |
| tu_split | 117 / 117 |
| tu_whole | 41 / 41 |
| unit | 22 / 32 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 380 | 373 | 63 |
| inline_asm | 178 | 178 | 17 |
| missing_header | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 24175 |
| type_mismatch | 5 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 959 | 895 | 559 |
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

- 94 × `expected identifier or '…'`
- 91 × `use of undeclared identifier '…'`
- 77 × `expected '…' after top level declarator`
- 67 × `assignment to cast is illegal, lvalue casts are not supported`
- 21 × `static declaration of '…' follows non-static declaration`
- 17 × `expected expression`
- 8 × `expected '…', '…', '…', or '…'`
- 2 × `expected '…'`
- 1 × `'…' and '…' are not pointers to compatible types`
- 1 × `use of undeclared identifier '…'; did you mean '…'?`
- 1 × `unexpected type name '…': expected expression`

## Source constructs a platform layer must replace

| Construct | occurrences | files |
|---|---|---|
| asm_block | 1969 | 35 |
| hw_literal | 30 | 14 |
| paired_single | 386 | 7 |
| mwcc_intrinsic | 796 | 124 |
| declspec_section | 14184 | 3495 |
| pragma | 24350 | 3002 |
