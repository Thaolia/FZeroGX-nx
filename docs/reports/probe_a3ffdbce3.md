# Port probe — fzero-gx-decomp `a3ffdbce3`

3865 C files (asm units excluded). Counts are clang diagnostics; a file with a fatal error stops early, so later errors in it are hidden.
Not probed, replaced by the port: `dol/os/OSLink.c` (`src/platform/os/os_module.c`).

## ppc32 (`powerpc-none-eabi`)

Files without errors: **3863/3865**

| Kind | clean / files |
|---|---|
| collapsed | 380 / 381 |
| data | 3382 / 3383 |
| tu_split | 45 / 45 |
| tu_whole | 25 / 25 |
| unit | 31 / 31 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 8 | 8 | 1 |
| inline_asm | 6 | 6 | 1 |
| missing_header | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 23524 |
| type_mismatch | 1 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 959 | 957 | 15 |
| car_colchg | 1 | 1 | 0 |
| customize | 75 | 75 | 0 |
| interview | 13 | 13 | 0 |
| main_rel | 2555 | 2555 | 0 |
| movie | 1 | 1 | 0 |
| movie_module | 145 | 145 | 0 |
| option | 4 | 4 | 0 |
| pilotpoint | 1 | 1 | 0 |
| profile | 26 | 26 | 0 |
| replay | 1 | 1 | 0 |
| sample | 1 | 1 | 0 |
| sel | 17 | 17 | 0 |
| story | 2 | 2 | 0 |
| title | 63 | 63 | 0 |
| winning | 1 | 1 | 0 |

Most frequent uncategorised errors:

- 5 × `expected '…', '…', '…', or '…'`
- 3 × `use of undeclared identifier '…'`

## a64 (`aarch64-none-elf`)

Files without errors: **3863/3865**

| Kind | clean / files |
|---|---|
| collapsed | 380 / 381 |
| data | 3382 / 3383 |
| tu_split | 45 / 45 |
| tu_whole | 25 / 25 |
| unit | 31 / 31 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 8 | 8 | 1 |
| inline_asm | 6 | 6 | 1 |
| missing_header | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 23524 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 959 | 957 | 15 |
| car_colchg | 1 | 1 | 0 |
| customize | 75 | 75 | 0 |
| interview | 13 | 13 | 0 |
| main_rel | 2555 | 2555 | 0 |
| movie | 1 | 1 | 0 |
| movie_module | 145 | 145 | 0 |
| option | 4 | 4 | 0 |
| pilotpoint | 1 | 1 | 0 |
| profile | 26 | 26 | 0 |
| replay | 1 | 1 | 0 |
| sample | 1 | 1 | 0 |
| sel | 17 | 17 | 0 |
| story | 2 | 2 | 0 |
| title | 63 | 63 | 0 |
| winning | 1 | 1 | 0 |

Most frequent uncategorised errors:

- 5 × `expected '…', '…', '…', or '…'`
- 3 × `use of undeclared identifier '…'`

## Source constructs a platform layer must replace

| Construct | occurrences | files |
|---|---|---|
| asm_block | 1917 | 41 |
| hw_literal | 21 | 10 |
| paired_single | 386 | 7 |
| mwcc_intrinsic | 779 | 117 |
| declspec_section | 13771 | 3441 |
| pragma | 23708 | 2994 |
