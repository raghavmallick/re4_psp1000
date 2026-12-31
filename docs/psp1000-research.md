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
- whether the reported largest free block can actually be allocated.

The program releases the test allocation and volatile-memory lock before displaying
the final free-memory figure. It does not modify the console or install a plugin.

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
