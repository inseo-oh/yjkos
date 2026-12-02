PROJECTDIR := $(CURDIR)/../..
TARGET      = $(OUTDIR)/boot1_$(ARCH).sys
TYPE        = boot1
CFLAGS     += -m32 -fno-stack-protector
CFLAGS     += -I$(PROJECTDIR)/include
CFLAGS     += -I$(PROJECTDIR)/src_boot/boot1/thirdparty/
CFLAGS     += -I$(PROJECTDIR)/src_boot/boot1/thirdparty/libelf/include

include $(PROJECTDIR)/support/build/common.mk

CFLAGS := $(filter-out -fstack-protector-all,$(CFLAGS))
CXXFLAGS := $(filter-out -fstack-protector-all,$(CXXFLAGS))
$(filter %_rm.o,$(OBJS)): CFLAGS := $(filter-out -m32,$(CFLAGS)) -m16
$(filter %_rm.o,$(OBJS)): CXXFLAGS := $(filter-out -m32,$(CXXFLAGS)) -m16

# The boot1 linker script emits a flat binary, so strip can't be used (and not needed anyway)
STRIP = true
