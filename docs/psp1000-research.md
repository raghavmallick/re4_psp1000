# PSP-1000 port research

This branch is an experimental research branch. It is not a claim that the existing
PSP-2000/3000 build runs on a PSP-1000.

## Current allocation baseline

The upstream code uses a 64 MB PSP memory profile and currently reserves:

| Allocation | Size |
|---|---:|
| GameCube-addressed main region (re4_main) | 18,768 KiB |
| Low-memory / DVD and sound region | 640 KiB |
| Core archive buffer | 2,304 KiB |
| Memory-card sound buffer | 128 KiB |
| Two GE command lists | 1,024 KiB |
| **Late allocations total** | **22,864 KiB** |
| Newlib / C heap | 16,384 KiB |
| Main game thread stack | 256 KiB |
| Linker runtime allowance | 3,072 KiB |
| PRX image | measured by the linker at build time |

The source currently defines RE4_LATE_KB=22956; the individually listed allocations
are 22,864 KiB. There is a 92 KiB difference between that declared budget and the sum of the individually listed allocations; its origin has not yet been resolved, so the conservative declared figure is retained.
The resulting requirement is well beyond the PSP-1000's 32 MB physical RAM. The
problem is not solved by changing only PSP_LARGE_MEMORY.

## First hardware measurement

Build port/devtest/memprobe and copy its EBOOT.PBP to
PSP/GAME/RE4MEM/EBOOT.PBP. Run **RE4 PSP-1000 Memory Probe** from the XMB on
the PSP-1000. It reports:

- free user-partition memory and the largest contiguous block;
- GE eDRAM size;
- CPU clock;
- whether the volatile memory partition can be locked and its size;
- whether the reported largest free block can actually be allocated;
- Memory Stick write/read throughput and whether random-offset writes preserve zero-filled holes and partial-page contents.

The program releases the test allocation and volatile-memory lock before displaying
the final free-memory figure. It also writes the same measurements and Memory Stick
I/O results to `PSP/GAME/RE4MEM/probe.txt`, which can be copied from the card after
running it. It does not modify the console or install a plugin.

## Optional upper-ARAM spill to Memory Stick

Create an empty file named `aramdisk.txt` next to the game's EBOOT to enable the experimental
disk-backed path. The sound allocator is below 7 MiB; the game's general ARAM free area
starts at 8 MiB. With the switch present, writes to ARAM addresses from 8 to 16 MiB are
stored in a temporary `aram.swap` file instead of allocating 64 KiB RAM pages. Reads use
the same offsets, and unwritten file holes return zeros like untouched emulated ARAM.
The file is removed on normal exit and truncated at the next start after a crash.

This is deliberately opt-in. It can avoid several MiB of upper-ARAM RAM pages, but the
actual saving depends on which pages the game touches. Memory Stick I/O can increase
room-transition and event-load times. The audio allocation region stays RAM-backed.
The log reports disk bytes and elapsed I/O time so the trade-off can be measured.

## PRX image-size experiment

The CI workflow also builds a second code-only profile with `-Os` applied to the
game, REL modules and PSP glue, then compares its PRX image size and linker memory
budget against the normal `-O2` build. The separate Media Engine pose kernel remains
at `-O2`: with `-Os`, GCC transformed its `memset` into an external call that the
Media Engine cannot execute, and the build's safety check rejected it. This is a
measurement only: smaller code can cost CPU time, so it must not become the default
without gameplay frame-time testing.

## Why the next changes must be measured

The current code has a fixed-address GameCube memory window and 13 logical heaps.
The renderer also has geometry and texture caches, and ARAM pages may consume
volatile memory, user-partition blocks or the C heap. Shrinking these blindly can
cause room-load failures, missing geometry, missing audio or allocator corruption.
A PSP-1000 profile therefore needs allocation high-water marks from real gameplay
and a memory map from the target hardware before its defaults can be chosen.

## Test limitation

PPSSPP is useful for boot and logic regression, but it does not validate PSP-1000
hardware behaviour or the 2 MB eDRAM constraints. The full RE4 build also requires
the user's own USA PS2 disc image (SLUS-21134) to generate local game data. Do not
commit or upload the disc image or converted game assets.
