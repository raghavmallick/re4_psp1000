/*
 * PSP-1000 memory probe.
 *
 * Run from the XMB on a PSP-1000 and photograph/copy the screen. This measures the
 * user partition available to a normal homebrew title, the largest contiguous
 * allocation, volatile memory and GE eDRAM. It does not install anything or keep
 * the test allocation after measuring it.
 */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspge.h>
#include <psppower.h>
#include <pspsysmem.h>
#include <pspiofilemgr.h>
#include <malloc.h>
#include <pspsuspend.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("RE4 PSP memory probe", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);
PSP_MAIN_THREAD_STACK_SIZE_KB(16);

static SceUID probe_log_file = -1;

static void probe_log_write(const char *line)
{
    if (probe_log_file < 0 || !line) {
        return;
    }
    u32 length = (u32)strlen(line), done = 0;
    while (done < length) {
        int n = sceIoWrite(probe_log_file, line + done, length - done);
        if (n <= 0) {
            break;
        }
        done += (u32)n;
    }
}

static u8 test_pattern(u32 offset)
{
    return (u8)((offset * 37u) ^ (offset >> 8) ^ 0x5Au);
}

/* Measure the exact random-offset and partial-page semantics used by the optional ARAM spill file. */
static void test_memstick_file(void)
{
    const char *path = "ms0:/PSP/GAME/RE4MEM/aramtest.tmp";
    const u32 chunk = 64 * 1024;
    const u32 total = 1024 * 1024;
    const u32 hole_offset = 2 * 1024 * 1024;
    u8 *buffer = (u8 *)memalign(64, chunk);
    if (!buffer) {
        printf("RE4 probe: memstick=NO_MEMORY\n");
        pspDebugScreenPrintf("Memory Stick test: NO MEMORY\n");
        probe_log_write("memstick=NO_MEMORY\n");
        return;
    }
    SceUID fd = sceIoOpen(path, PSP_O_RDWR | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) {
        printf("RE4 probe: memstick=OPEN_FAILED code=%08x\n", (unsigned)fd);
        pspDebugScreenPrintf("Memory Stick test: OPEN FAILED\n");
        {
            char line[80];
            snprintf(line, sizeof line, "memstick=OPEN_FAILED code=%08x\n", (unsigned)fd);
            probe_log_write(line);
        }
        free(buffer);
        return;
    }

    u64 t0 = sceKernelGetSystemTimeWide();
    int write_ok = 1;
    for (u32 base = 0; base < total; base += chunk) {
        for (u32 i = 0; i < chunk; i++) {
            buffer[i] = test_pattern(base + i);
        }
        u32 done = 0;
        while (done < chunk) {
            int n = sceIoWrite(fd, buffer + done, chunk - done);
            if (n <= 0) {
                write_ok = 0;
                break;
            }
            done += (u32)n;
        }
        if (!write_ok) {
            break;
        }
    }
    u64 write_us = sceKernelGetSystemTimeWide() - t0;

    int read_ok = write_ok && sceIoLseek32(fd, 0, PSP_SEEK_SET) == 0;
    t0 = sceKernelGetSystemTimeWide();
    for (u32 base = 0; read_ok && base < total; base += chunk) {
        u32 done = 0;
        while (done < chunk) {
            int n = sceIoRead(fd, buffer + done, chunk - done);
            if (n <= 0) {
                read_ok = 0;
                break;
            }
            done += (u32)n;
        }
        for (u32 i = 0; read_ok && i < chunk; i++) {
            if (buffer[i] != test_pattern(base + i)) {
                read_ok = 0;
            }
        }
    }
    u64 read_us = sceKernelGetSystemTimeWide() - t0;

    /* Write a partial page beyond EOF, then verify that the intervening hole and unwritten
     * bytes in that page read as zero (the file-backed ARAM page's required initial state). */
    int hole_ok = sceIoLseek32(fd, hole_offset + 4096, PSP_SEEK_SET) == (int)(hole_offset + 4096);
    memset(buffer, 0xA5, 4096);
    if (hole_ok) {
        hole_ok = sceIoWrite(fd, buffer, 4096) == 4096;
    }
    if (hole_ok) {
        hole_ok = sceIoLseek32(fd, hole_offset, PSP_SEEK_SET) == (int)hole_offset;
    }
    if (hole_ok) {
        u32 done = 0;
        while (done < chunk) {
            int n = sceIoRead(fd, buffer + done, chunk - done);
            if (n < 0) {
                hole_ok = 0;
                break;
            }
            if (!n) {
                break; /* mirror aram_disk_read(): EOF in an unwritten tail is zero-filled */
            }
            done += (u32)n;
        }
        if (done < chunk) {
            memset(buffer + done, 0, chunk - done);
        }
        for (u32 i = 0; hole_ok && i < chunk; i++) {
            u8 expected = i >= 4096 && i < 8192 ? 0xA5 : 0;
            if (buffer[i] != expected) {
                hole_ok = 0;
            }
        }
    }
    sceIoClose(fd);
    sceIoRemove(path);
    free(buffer);

    u32 write_kib_s = write_us ? (u32)(((u64)total * 1000000u) / (write_us * 1024u)) : 0;
    u32 read_kib_s = read_us ? (u32)(((u64)total * 1000000u) / (read_us * 1024u)) : 0;
    printf("RE4 probe: memstick_write=%u KiB/s read=%u KiB/s readback=%s sparse_partial_page=%s\n",
           (unsigned)write_kib_s, (unsigned)read_kib_s, read_ok ? "PASS" : "FAIL", hole_ok ? "PASS" : "FAIL");
    {
        char line[160];
        snprintf(line, sizeof line, "memstick_write=%u KiB/s read=%u KiB/s readback=%s sparse_partial_page=%s\n",
                 (unsigned)write_kib_s, (unsigned)read_kib_s, read_ok ? "PASS" : "FAIL", hole_ok ? "PASS" : "FAIL");
        probe_log_write(line);
    }
    pspDebugScreenPrintf("Memory Stick write   : %u KiB/s\n", (unsigned)write_kib_s);
    pspDebugScreenPrintf("Memory Stick read    : %u KiB/s\n", (unsigned)read_kib_s);
    pspDebugScreenPrintf("File readback        : %s\n", read_ok ? "PASS" : "FAIL");
    pspDebugScreenPrintf("Sparse/partial page  : %s\n", hole_ok ? "PASS" : "FAIL");
}

static void report_memory(void)
{
    /* Measure the ordinary user partition before reserving volatile memory. */
    unsigned total_before = sceKernelTotalFreeMemSize();
    unsigned largest_before = sceKernelMaxFreeMemSize();
    SceUID block = sceKernelAllocPartitionMemory(PSP_MEMORY_PARTITION_USER, "re4_memprobe",
                                                  PSP_SMEM_Low, largest_before, 0);
    int alloc_result = block >= 0;
    if (block >= 0) {
        sceKernelFreePartitionMemory(block);
    }
    unsigned total_after_test = sceKernelTotalFreeMemSize();

    /* The 4 MB volatile area is separate from the normal user partition. */
    void *volatile_mem = 0;
    int volatile_size = 0;
    int volatile_result = sceKernelVolatileMemTryLock(0, &volatile_mem, &volatile_size);

    pspDebugScreenInit();
    pspDebugScreenSetTextColor(0xffffffff);
    pspDebugScreenPrintf("Resident Evil 4 PSP-1000 research\n");
    pspDebugScreenPrintf("--------------------------------\n");
    pspDebugScreenPrintf("User partition free : %u KiB\n", total_before >> 10);
    pspDebugScreenPrintf("Largest free block  : %u KiB\n", largest_before >> 10);
    pspDebugScreenPrintf("Largest alloc test  : %s\n", alloc_result ? "PASS" : "FAIL");
    pspDebugScreenPrintf("Free after test     : %u KiB\n", total_after_test >> 10);
    pspDebugScreenPrintf("GE eDRAM            : %u KiB\n", sceGeEdramGetSize() >> 10);
    pspDebugScreenPrintf("CPU clock           : %u MHz\n", scePowerGetCpuClockFrequency());
    pspDebugScreenPrintf("Volatile lock       : 0x%08x\n", (unsigned)volatile_result);
    if (volatile_result == 0) {
        pspDebugScreenPrintf("Volatile memory     : %u KiB at %p\n", (unsigned)volatile_size >> 10,
                             volatile_mem);
        sceKernelVolatileMemUnlock(0);
    }

    printf("RE4 probe: free=%u KiB largest=%u KiB alloc=%s eDRAM=%u KiB clock=%u MHz volatile=%08x size=%u KiB\n",
           total_before >> 10, largest_before >> 10, alloc_result ? "PASS" : "FAIL",
           sceGeEdramGetSize() >> 10, scePowerGetCpuClockFrequency(), (unsigned)volatile_result,
           volatile_result == 0 ? (unsigned)volatile_size >> 10 : 0);
    {
        char line[256];
        snprintf(line, sizeof line, "free=%u KiB largest=%u KiB alloc=%s eDRAM=%u KiB clock=%u MHz volatile=%08x size=%u KiB\n",
                 (unsigned)(total_before >> 10), (unsigned)(largest_before >> 10), alloc_result ? "PASS" : "FAIL",
                 (unsigned)(sceGeEdramGetSize() >> 10), (unsigned)scePowerGetCpuClockFrequency(),
                 (unsigned)volatile_result, volatile_result == 0 ? (unsigned)volatile_size >> 10 : 0);
        probe_log_write(line);
    }
}

int main(void)
{
    probe_log_file = sceIoOpen("ms0:/PSP/GAME/RE4MEM/probe.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    report_memory();
    test_memstick_file();
    pspDebugScreenPrintf("\nPlease photograph this screen.\n");
    pspDebugScreenPrintf("Press HOME to exit.\n");
    probe_log_write("probe complete\n");
    if (probe_log_file >= 0) {
        sceIoClose(probe_log_file);
        probe_log_file = -1;
    }

    /* The CI headless smoke test creates this marker on its emulated memory stick.
     * Real PSP installs do not have it, so the measured values stay on screen. */
    SceUID marker = sceIoOpen("ms0:/PSP/GAME/RE4MEM/exitprobe.txt", PSP_O_RDONLY, 0);
    if (marker >= 0) {
        sceIoClose(marker);
        printf("RE4 probe: headless exit marker found\n");
        sceKernelExitGame();
        return 0;
    }
    for (;;) {
        sceKernelDelayThread(1000000);
    }
    return 0;
}
