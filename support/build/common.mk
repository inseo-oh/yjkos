ifndef ARCH
$(error ARCH is not set)
endif
ifndef ARCH
$(error ARCH is not set)
endif

TOOLCHAIN_BINDIR  = $(PROJECTDIR)/toolchan/bin
OUTDIR            = $(PROJECTDIR)/out/$(ARCH)

C_SRCS        := $(shell find . -name '*.c' | sed 's/^.\///')
C_SRCS        += $(shell find $(PROJECTDIR)/src_tbox -name '*.c' | sed 's/^.\///')
C_OBJ_NAMES    = $(patsubst %.c, %.o, $(C_SRCS))
CXX_SRCS      := $(shell find . -name '*.cc' | sed 's/^.\///')
CXX_SRCS      += $(shell find $(PROJECTDIR)/src_tbox -name '*.cc' | sed 's/^.\///')
# The bootloader does not provide heap allocation hooks.
ifeq ($(TYPE),boot1)
CXX_SRCS      := $(filter-out %/new.cc %/vector.cc %/strdup.cc,$(CXX_SRCS))
endif
CXX_OBJ_NAMES  = $(patsubst %.cc, %.o, $(CXX_SRCS))
ASM_SRCS      := $(shell find . -name '*.S' | sed 's/^.\///')
ASM_OBJ_NAMES  = $(patsubst %.S, %.o, $(ASM_SRCS))
OBJ_NAMES      = $(C_OBJ_NAMES) $(CXX_OBJ_NAMES) $(ASM_OBJ_NAMES)

TARGET_NOSTRIP = $(TARGET)-nostrip
OBJDIR         = $(OUTDIR)/obj/$(TYPE)


include $(PROJECTDIR)/support/build/$(ARCH)cfg.mk
CC            = $(TOOLCHAIN_BINDIR)/$(ARCH_CC)
CXX           = $(TOOLCHAIN_BINDIR)/$(ARCH_CXX)
STRIP         = $(TOOLCHAIN_BINDIR)/$(ARCH_STRIP)
OBJCOPY       = $(TOOLCHAIN_BINDIR)/$(ARCH_OBJCOPY)

OBJS      = $(addprefix $(OBJDIR)/, $(OBJ_NAMES))
DEPS      = $(patsubst %.o, %.d, $(OBJS))
OBJDIRS   = $(sort $(dir $(OBJS)))

CFLAGS += -DPRINTF_DISABLE_SUPPORT_FLOAT
CFLAGS += -Wall -Wextra -Werror -pedantic
CFLAGS += -I$(PROJECTDIR)/include
CFLAGS += -I$(PROJECTDIR)/src_tbox/thirdparty/
CFLAGS += -ffreestanding -fstack-protector-all
CFLAGS += -Wno-error=unused-function -Wno-error=unused-const-variable -g 
# CFLAGS += -fsanitize=undefined
CFLAGS += -O3 -fno-omit-frame-pointer
CFLAGS += -std=c11
CFLAGS += $(ARCH_CFLAGS)
CXXFLAGS := $(filter-out -std=c11,$(CFLAGS))
CXXFLAGS += -std=c++98 -D__STDC_LIMIT_MACROS
CXXFLAGS += -fno-exceptions -fno-rtti
CXXFLAGS += -fno-unwind-tables -fno-asynchronous-unwind-tables

LINK_EXTRAFLAGS  = -Wno-error=stringop-overflow
LINK_EXTRAFLAGS += -nostdlib -T $(PROJECTDIR)/support/build/$(TYPE).ld -lgcc

all: $(TARGET)

clean:
	@rm -f $(OBJS) $(DEPS) $(TARGET)

cleandep:
	@rm -f $(DEPS)

prepare:
	@mkdir -p $(OBJDIRS)

$(OBJDIR)/%.o: %.c
	$(info [Target C]       $@)
	@$(CC) -o $@ -c -MMD $< $(CFLAGS)

$(OBJDIR)/%.o: %.cc
	$(info [Target CXX]     $@)
	@$(CXX) -o $@ -c -MMD $< $(CXXFLAGS)

$(OBJDIR)/%.o: %.S
	$(info [Target ASM]     $@)
	@$(CC) -o $@ -c -MMD $< $(CFLAGS) -DYJKERNEL_ASMFILE

$(TARGET_NOSTRIP): prepare $(OBJS)
	$(info [Target Exec]    $(TARGET_NOSTRIP))
	@$(CC) -o $(TARGET_NOSTRIP) $(OBJS) $(CFLAGS) $(LINK_EXTRAFLAGS)

$(TARGET): $(TARGET_NOSTRIP)
	$(info [Target Strip]   $(TARGET))
	@cp $(TARGET_NOSTRIP) $(TARGET)
	@$(STRIP) $(TARGET)

-include $(DEPS)

.PHONY: all prepare clean cleandep
