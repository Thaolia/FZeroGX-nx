# Port probe with src/compat — fzero-gx-decomp `763f0b294`

3862 C files (asm units excluded). Counts are clang diagnostics; a file with a fatal error stops early, so later errors in it are hidden.
Not probed, replaced by the port: `dol/os/OSLink.c` (`src/platform/os/os_module.c`).

## a64 (`aarch64-none-elf`)

Files without errors: **3860/3862**

| Kind | clean / files |
|---|---|
| collapsed | 301 / 302 |
| data | 3378 / 3379 |
| tu_split | 86 / 86 |
| tu_whole | 63 / 63 |
| unit | 32 / 32 |

| Error category | diagnostics | distinct sites | files affected |
|---|---|---|---|
| other | 8 | 8 | 1 |
| inline_asm | 6 | 6 | 1 |
| missing_header | 1 | 1 | 1 |

| Warning category | diagnostics |
|---|---|
| pragma | 23535 |

| Module | files | clean | errors |
|---|---|---|---|
| main | 959 | 957 | 15 |
| car_colchg | 1 | 1 | 0 |
| customize | 75 | 75 | 0 |
| interview | 13 | 13 | 0 |
| main_rel | 2554 | 2554 | 0 |
| movie | 1 | 1 | 0 |
| movie_module | 144 | 144 | 0 |
| option | 4 | 4 | 0 |
| pilotpoint | 1 | 1 | 0 |
| profile | 26 | 26 | 0 |
| replay | 1 | 1 | 0 |
| sample | 1 | 1 | 0 |
| sel | 17 | 17 | 0 |
| story | 2 | 2 | 0 |
| title | 62 | 62 | 0 |
| winning | 1 | 1 | 0 |

Most frequent uncategorised errors:

- 5 × `expected '…', '…', '…', or '…'`
- 3 × `use of undeclared identifier '…'`

## Source constructs a platform layer must replace

| Construct | occurrences | files |
|---|---|---|
| asm_block | 1913 | 38 |
| hw_literal | 21 | 10 |
| paired_single | 386 | 7 |
| mwcc_intrinsic | 779 | 118 |
| declspec_section | 13777 | 3438 |
| pragma | 23719 | 2991 |
