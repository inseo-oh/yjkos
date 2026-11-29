PROJECTDIR       := ../
TOOLCHAIN_BINDIR ?= $(PROJECTDIR)/toolchain/bin
AS               := $(TOOLCHAIN_BINDIR)/i386-elf-as
LD               := $(TOOLCHAIN_BINDIR)/i386-elf-ld
OUTDIR            = $(PROJECTDIR)/out/$(ARCH)
TARGET_BOOT0     := $(OUTDIR)/boot0_$(ARCH).bin
TARGET_BOOT1     := $(OUTDIR)/boot1_$(ARCH).sys

all: $(TARGET_BOOT0) $(TARGET_BOOT1)

$(OUTDIR):
	@mkdir -p $@

$(OUTDIR)/%.o: %.S | $(OUTDIR)
	$(AS) --32 -o $@ $<

$(TARGET_BOOT0): $(OUTDIR)/boot0.o
	$(LD) -m elf_i386 -Ttext 0x7c00 --oformat binary -e _start -o $@ $<

$(TARGET_BOOT1): $(OUTDIR)/boot1.o
	$(LD) -m elf_i386 -Ttext 0x9000 --oformat binary -e _start -o $@ $<

clean:
	rm -rf $(OUTDIR)

.PHONY: all clean
