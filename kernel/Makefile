PROJECTDIR := $(CURDIR)/..
TARGET      = $(OUTDIR)/bootroot/boot/yjkernel
OBJDIR      = $(OUTDIR)/obj
CFLAGS     += -I$(PROJECTDIR)/include
CFLAGS     += -I$(PROJECTDIR)/kernel/thirdparty/
CFLAGS     += -I$(PROJECTDIR)/kernel/thirdparty/libelf/include
CFLAGS     += -DYJKERNEL_SOURCE

include $(PROJECTDIR)/support/build/common.mk
