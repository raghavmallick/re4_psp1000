TARGET = memprobe
OBJS = memprobe.o
BUILD_PRX = 0
PSP_FW_VERSION = 661
PSP_LARGE_MEMORY = 0
CFLAGS = -O2 -G0 -Wall
LIBS =
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = RE4 PSP-1000 Memory Probe
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
LIBS += -lpspge -lpsppower -lpspuser
