PROJECTDIR       := ../../
TOOLCHAIN_BINDIR ?= $(PROJECTDIR)/toolchain/bin
AS               := $(TOOLCHAIN_BINDIR)/i386-elf-as
LD               := $(TOOLCHAIN_BINDIR)/i386-elf-ld
OUTDIR            = $(PROJECTDIR)/out/$(ARCH)
TARGET           := $(OUTDIR)/boot0_$(ARCH).bin

all: $(TARGET)

$(OUTDIR):
	@mkdir -p $@

$(OUTDIR)/%.o: %.S | $(OUTDIR)
	$(AS) --32 -o $@ $<

$(TARGET): $(OUTDIR)/boot0.o
	$(LD) -m elf_i386 -Ttext 0x7c00 --oformat binary -e _start -o $@ $<

clean:
	rm -rf $(OUTDIR)

.PHONY: all clean
