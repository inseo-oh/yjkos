PROJECTDIR := $(CURDIR)/../..
TARGET      = $(OUTDIR)/boot1_$(ARCH).sys
TYPE        = boot1
CFLAGS     += -m16

include $(PROJECTDIR)/support/build/common.mk

# The boot1 linker script emits a flat binary, so strip can't be used (and not needed anyway)
STRIP = true
