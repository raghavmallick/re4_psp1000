TARGET = memprobe
OBJS = memprobe.o
BUILD_PRX = 0
PSP_FW_VERSION = 661
CFLAGS = -O2 -G0 -Wall
LIBS = -lpspdebug -lpspge -lpsppower -lpspsysmem -lpspsuspend
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = RE4 PSP-1000 Memory Probe
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
