# MemScope

[![CI_CD](https://github.com/DimitriiTkachreal/memscope/actions/workflows/ci_cd.yml/badge.svg)](https://github.com/DimitriiTkachreal/memscope/actions/workflows/ci_cd.yml)

Desktop utility for static analysis of microcontroller memory usage.
MemScope parses a linked `.elf` firmware image, computes Flash and RAM
usage against the limits of the selected MCU and shows the largest symbols.

- Flash usage: `.text + .rodata + .data`
- RAM usage: `.data + .bss`
- Usage above 90 % of the MCU limit is shown in red.

## Modules

| Module          | IDEF0 block | Function                                          |
|-----------------|-------------|---------------------------------------------------|
| `main`          | —           | Program entry, passes data between A1 and A5      |
| `gui`           | A1          | Firmware file and MCU selection, GTK 3            |
| `elf_parser`    | A2          | ELF32 header, section and symbol table parsing    |
| `mcu_db`        | A3          | MCU Flash and RAM limits from `mcu_db.csv`        |
| `analyzer_core` | A4          | Usage calculation, 90 % threshold, symbol sorting |
| `gui`           | A5          | Pie charts, symbol table, error dialog            |

`elf_parser`, `mcu_db` and `analyzer_core` form the `memscope_core` static
library without GTK dependencies. `elf_parser` uses its own ELF32
definitions and does not need `<elf.h>`.

```
include/   public headers of all modules
src/       module sources
data/      mcu_db.csv
tests/     unit and integration tests, ARM test firmware source
```

## Continuous integration

Workflow `.github/workflows/ci_cd.yml` runs on every push and pull request to `main`.
It prints the commit author, builds MemScope in Release mode, runs `ctest` and,
for pushes to `main`, publishes a release `v0.1.N` with `memscope-linux-x86_64.tar.gz`.

## Dependencies

Ubuntu or WSL2 Ubuntu:

```sh
sudo apt install build-essential cmake pkg-config libgtk-3-dev
# optional, for the firmware tests:
sudo apt install gcc-arm-none-eabi binutils-arm-none-eabi
```

Windows, MSYS2 UCRT64 shell:

```sh
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake \
          mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-pkgconf \
          mingw-w64-ucrt-x86_64-gtk3
# optional, for the firmware tests:
pacman -S mingw-w64-ucrt-x86_64-arm-none-eabi-gcc
```

## Build

```sh
cmake -S . -B build
cmake --build build
```

In MSYS2 add `-G Ninja` to the first command.

Core library and tests only, without GTK:

```sh
cmake -S . -B build -DMEMSCOPE_BUILD_GUI=OFF
cmake --build build
```

MemScope reads the MCU database at startup from the first existing location:

1. the file given with `--db path/to/mcu_db.csv`;
2. `data/mcu_db.csv` in the source tree, so edits apply after a restart
   without rebuilding;
3. `mcu_db.csv` next to the executable; the build keeps this copy up to date.

## Run

```sh
./build/memscope
```

1. Select the firmware `.elf` file in the **Firmware** field.
2. Select the MCU in the **MCU** list.
3. Read Flash and RAM usage on the pie charts and the symbol list sorted by
   size. Click a column header to sort by another column.

A file that is not a 32-bit ELF image produces an error dialog.

The firmware and the MCU can be preselected from the command line:

```sh
./build/memscope build/tests/firmware.elf STM32F103C8
```

## Tests

```sh
ctest --test-dir build --output-on-failure
```

| Test                   | Checks                                                       |
|------------------------|--------------------------------------------------------------|
| `elf_error_codes`      | Error codes for text, empty, ELF64 and missing files         |
| `mcu_db`               | CSV loading, case-insensitive lookup, byte limits, errors    |
| `analyzer_core`        | Usage math, 90 % threshold, sort order                       |
| `gui_smoke`            | Main window builds and exits; skipped without a display      |
| `elf_sections_vs_size` | Section sizes against `arm-none-eabi-size -A`, symbols       |
| `pipeline`             | A2 → A3 → A4 on the test firmware for every MCU in the CSV   |

`elf_sections_vs_size` and `pipeline` build `tests/fixtures/firmware.c` for
Cortex-M3 and run only when `arm-none-eabi-gcc` is found.

## MCU database

`data/mcu_db.csv` holds one MCU per line after the header:

```
vendor,model,flash_kb,ram_kb
STMicroelectronics,STM32F103C8,64,20
```

- `flash_kb`, `ram_kb`: positive integers in KiB.
- `model`: name shown in the MCU list; lookup ignores case.
- A malformed line stops loading; the error names the line number.

Included models: STM32F103C8, STM32F401RE, STM32F411CE, ATmega328P,
nRF52832, RP2040.

RP2040 has no internal Flash. The database lists 2048 KiB, the typical
external QSPI Flash size of RP2040 boards.
