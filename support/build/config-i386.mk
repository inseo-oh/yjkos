ARCH_CC         = i386-elf-gcc
ARCH_CXX        = i386-elf-g++
ARCH_STRIP      = i386-elf-strip
ARCH_OBJCOPY    = i386-elf-objcopy

ARCH_CFLAGS     = -mgeneral-regs-only -mno-mmx -mno-sse -mno-sse2 
ARCH_CFLAGS    += -I$(PROJECT_DIR)/toolchan/$(ARCH)/include
ARCH_CFLAGS    += -DYJKERNEL_ARCH_I386
ARCH_CFLAGS    += -DYJKERNEL_ARCH_TRAP_COUNT=256
ARCH_CFLAGS    += -mno-80387

ARCH_LDSCRIPT   = link.ld
