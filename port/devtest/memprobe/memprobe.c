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
#include <pspsuspend.h>
#include <stdio.h>

PSP_MODULE_INFO("RE4 PSP memory probe", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);
PSP_MAIN_THREAD_STACK_SIZE_KB(16);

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

    pspDebugScreenPrintf("\nPlease photograph this screen.\n");
    pspDebugScreenPrintf("Press HOME to exit.\n");
}

int main(void)
{
    report_memory();
    for (;;) {
        sceKernelDelayThread(1000000);
    }
    return 0;
}
