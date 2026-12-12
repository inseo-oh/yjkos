ARCH              ?= i386
OUTDIR            = out/$(ARCH)
BOOTROOT          = $(OUTDIR)/bootroot
HARDDISK          = $(OUTDIR)/harddisk.img
HARDDISK_MTOOLSRC = $(OUTDIR)/harddisk.mtoolsrc
HARDDISK_INPUTS   = $(shell find support/harddisk -print)
TOOLCHAIN_BINDIR  = toolchan/bin

all: floppy

prepare:
	@$(MAKE) -f support/tools/bldtool.mk ARCH=$(ARCH)
	@./support/tools/genvers.sh > include/kernel/version.hh

user-yjkos:
	@$(MAKE) -C src_user/yjkos ARCH=$(ARCH)

kernel: prepare user-yjkos
	@$(MAKE) -C src_krnl ARCH=$(ARCH)

floppy: prepare kernel
	make -C src_boot ARCH=$(ARCH)
	mformat -C -i $(OUTDIR)/YJKOS_$(ARCH).img -f 1440 -B $(OUTDIR)/boot0_$(ARCH).bin ::
	mcopy -i $(OUTDIR)/YJKOS_$(ARCH).img $(OUTDIR)/boot1_$(ARCH).sys ::/BOOT1.SYS
	mcopy -i $(OUTDIR)/YJKOS_$(ARCH).img $(BOOTROOT)/boot/yjkernel ::/YJKERNEL.SYS

clean:
	@$(MAKE) -C src_krnl ARCH=$(ARCH) clean
	@rm -rf out

$(HARDDISK_MTOOLSRC):
	mkdir -p $(OUTDIR)
	printf 'drive c:\n  file="%s"\n  partition=1\n' "$(abspath $(HARDDISK))" > $@

$(HARDDISK): $(HARDDISK_MTOOLSRC) $(HARDDISK_INPUTS)
	rm -f $(HARDDISK)
	truncate -s 32M $@
	MTOOLSRC="$(HARDDISK_MTOOLSRC)" mpartition -I c:
	MTOOLSRC="$(HARDDISK_MTOOLSRC)" mpartition -c -b 2048 c:
	MTOOLSRC="$(HARDDISK_MTOOLSRC)" mformat c:
	MTOOLSRC="$(HARDDISK_MTOOLSRC)" mcopy -s support/harddisk c:/

run: floppy $(HARDDISK)
	qemu-system-i386 \
		-s \
		-drive file=$(OUTDIR)/YJKOS_$(ARCH).img,format=raw,if=floppy \
		-drive file=$(HARDDISK),format=raw,if=ide,index=0 \
		-boot a \
		-m 1M \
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

.PHONY: all clean kernel user-yjkos run fmt
