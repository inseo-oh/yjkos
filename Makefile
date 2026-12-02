ARCH            ?= i386
OUTDIR           = out/$(ARCH)
BOOTROOT         = $(OUTDIR)/bootroot
ISO_NAME         = $(OUTDIR)/YJKOS_$(ARCH).iso
TOOLCHAIN_BINDIR = toolchain/bin

all: floppy

prepare:
	@$(MAKE) -f support/tools/build_toolchain.mk ARCH=$(ARCH)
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

floppy: prepare kernel
	make -C src_bootstrap ARCH=$(ARCH)
	mformat -C -i $(OUTDIR)/YJKOS_$(ARCH).img -f 1440 -B $(OUTDIR)/boot0_$(ARCH).bin ::
	mcopy -i $(OUTDIR)/YJKOS_$(ARCH).img $(OUTDIR)/boot1_$(ARCH).sys ::/BOOT1.SYS
	mcopy -i $(OUTDIR)/YJKOS_$(ARCH).img $(BOOTROOT)/boot/yjkernel ::/YJKERNEL.SYS

clean:
	@$(MAKE) -C src_kernel ARCH=$(ARCH) clean
	@rm -rf out

run-cdrom: all
	@support/tools/run.py

run: floppy
	qemu-system-i386 \
		-drive file=$(OUTDIR)/YJKOS_$(ARCH).img,format=raw,if=floppy \
		-boot a \
		-m 16M \
		-no-reboot \
		-no-shutdown \
		-nographic

.PHONY: all clean kernel user-yjkos iso run-cdrom run
