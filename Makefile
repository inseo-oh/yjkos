ARCH            ?= i586
OUTDIR           = out/$(ARCH)
BOOTROOT         = $(OUTDIR)/bootroot
ISO_NAME         = $(OUTDIR)/YJKOS_$(ARCH).iso
TOOLCHAIN_BINDIR = toolchain/bin

all: iso

prepare:
	@MAKEJOBS=$(MAKEJOBS) support/tools/buildtoolchain.sh $(ARCH)
	@mkdir -p $(BOOTROOT) $(BOOTROOT)/boot $(BOOTROOT)/boot/grub
	@cp support/res/grub.cfg $(BOOTROOT)/boot/grub/
	@./support/tools/genversionfile.sh > include/kernel/version.h

user-yjkos:
	@$(MAKE) -C src_userspace/yjkos ARCH=$(ARCH)

kernel: prepare user-yjkos
	@$(MAKE) -C src_kernel ARCH=$(ARCH) KDOOM=$(KDOOM)
	@$(TOOLCHAIN_BINDIR)/grub-file --is-x86-multiboot $(BOOTROOT)/boot/yjkernel

iso: prepare kernel
	$(info [Target ISO]     $(ISO_NAME))
	$(TOOLCHAIN_BINDIR)/grub-mkrescue -o $(ISO_NAME) $(BOOTROOT)

clean:
	@$(MAKE) -C src_kernel ARCH=$(ARCH) clean
	@rm -rf out

run: all
	@support/tools/run.py

.PHONY: all clean kernel user-yjkos iso