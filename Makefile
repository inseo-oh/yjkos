ARCH            ?= i386
OUTDIR           = out/$(ARCH)
BOOTROOT         = $(OUTDIR)/bootroot
ISO_NAME         = $(OUTDIR)/YJKOS_$(ARCH).iso
TOOLCHAIN_BINDIR = toolchan/bin

all: floppy fmt

prepare:
	@$(MAKE) -f support/tools/bldtool.mk ARCH=$(ARCH)
	@mkdir -p $(BOOTROOT) $(BOOTROOT)/boot $(BOOTROOT)/boot/grub
	@cp support/res/grub.cfg $(BOOTROOT)/boot/grub/
	@./support/tools/genvers.sh > include/kernel/version.hh

user-yjkos:
	@$(MAKE) -C src_user/yjkos ARCH=$(ARCH)

kernel: prepare user-yjkos
	@$(MAKE) -C src_krnl ARCH=$(ARCH) KDOOM=$(KDOOM)
	@$(TOOLCHAIN_BINDIR)/grub-file --is-x86-multiboot $(BOOTROOT)/boot/yjkernel

iso: prepare kernel
	$(info [Target ISO]     $(ISO_NAME))
	$(TOOLCHAIN_BINDIR)/grub-mkrescue -o $(ISO_NAME) $(BOOTROOT)

floppy: prepare kernel
	make -C src_boot ARCH=$(ARCH)
	mformat -C -i $(OUTDIR)/YJKOS_$(ARCH).img -f 1440 -B $(OUTDIR)/boot0_$(ARCH).bin ::
	mcopy -i $(OUTDIR)/YJKOS_$(ARCH).img $(OUTDIR)/boot1_$(ARCH).sys ::/BOOT1.SYS
	mcopy -i $(OUTDIR)/YJKOS_$(ARCH).img $(BOOTROOT)/boot/yjkernel ::/YJKERNEL.SYS

clean:
	@$(MAKE) -C src_krnl ARCH=$(ARCH) clean
	@rm -rf out

run-cdrom: all
	@support/tools/run.py

run: floppy
	qemu-system-i386 \
		-s \
		-drive file=$(OUTDIR)/YJKOS_$(ARCH).img,format=raw,if=floppy \
		-boot a \
		-m 16M \
		-no-reboot \
		-no-shutdown \
		-nographic

fmt:
	@find . -type f \
		\( -iname '*.c' -o -iname '*.h' -o -iname '*.cc' -o -iname '*.hh' \
		-o -iname '*.cpp' -o -iname '*.hpp' -o -iname '*.cxx' -o -iname '*.hxx' \) \
		! -path './.git/*' ! -path './out/*' ! -path './toolchan/*' \
		! -path '*/thirdparty/*' ! -path '*/third-party/*' -print0 \
		| xargs -0 -r clang-format -i

.PHONY: all clean kernel user-yjkos iso run-cdrom run fmt
