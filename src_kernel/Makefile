PROJECTDIR := $(CURDIR)/..
TARGET      = $(OUTDIR)/bootroot/boot/yjkernel
CFLAGS     += -I$(PROJECTDIR)/include
CFLAGS     += -I$(PROJECTDIR)/src_kernel/thirdparty/
CFLAGS     += -I$(PROJECTDIR)/src_kernel/thirdparty/libelf/include
CFLAGS     += -DYJKERNEL_SOURCE
TYPE        = kernel

include $(PROJECTDIR)/support/build/common.mk

USERSPACE_INIT := $(OUTDIR)/yjkos.sys
USERSPACE_INIT_OBJ := $(OBJDIR)/yjkos_sys.o

OBJS += $(USERSPACE_INIT_OBJ)
$(TARGET_NOSTRIP): $(USERSPACE_INIT_OBJ)

$(USERSPACE_INIT_OBJ): $(USERSPACE_INIT)
	@echo "[Target InitObj] $@"
	@mkdir -p $(OBJDIR)
	@cd $(OUTDIR) && $(TOOLCHAIN_BINDIR)/i386-elf-objcopy \
		-I binary -O elf32-i386 -B i386 \
		yjkos.sys obj/$(TYPE)/yjkos_sys.o
