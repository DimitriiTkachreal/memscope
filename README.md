# MemScope

Desktop utility for static analysis of microcontroller memory usage.
MemScope parses a linked `.elf` firmware image, computes Flash and RAM
usage against the limits of the selected MCU and shows the largest symbols.

## Modules

| Module          | Function                                              |
|-----------------|-------------------------------------------------------|
| `main`          | Program entry, calls modules in order A1 to A5        |
| `gui`           | A1 input selection, A5 result display, GTK 3          |
| `elf_parser`    | A2 ELF32 header, section and symbol table parsing     |
| `mcu_db`        | A3 MCU Flash and RAM limits from `data/mcu_db.csv`    |
| `analyzer_core` | A4 usage calculation, thresholds, symbol sorting      |

`elf_parser`, `mcu_db` and `analyzer_core` form the `memscope_core` static
library without GTK dependencies.

## MCU database

`data/mcu_db.csv` holds one MCU per line in the format
`vendor,model,flash_kb,ram_kb`. Sizes are in KiB.

RP2040 has no internal Flash. The database lists 2048 KiB, the typical
external QSPI Flash size of RP2040 boards.

## Build

Requirements: C11 compiler, CMake 3.16 or newer, GTK 3 development files.

```sh
cmake -S . -B build
cmake --build build
```

Build the core library only, without GTK:

```sh
cmake -S . -B build -DMEMSCOPE_BUILD_GUI=OFF
```

## Tests

```sh
ctest --test-dir build --output-on-failure
```
