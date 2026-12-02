SUPPORT_DIR := $(CURDIR)/support
PREFIX      := $(CURDIR)/toolchain
DOWNLOAD_DIR:= $(PREFIX)/downloads
SRC_DIR     := $(PREFIX)/src
BUILD_DIR   := $(PREFIX)/build-$(ARCH)
MARKERS     := $(PREFIX)/markers-$(ARCH)
NEW_PATH    := $(PREFIX)/bin:$(PATH)

RM    := rm
CURL  := curl -fsSL --retry 3
TOUCH := touch
TAR   := tar
MKDIR := mkdir

ifeq ($(ARCH),i386)
	TARGET := i386-elf
else
	$(error Unknown arch $(ARCH))
endif

################################################################################
# Versions we want to use
# 
# Run "make clean" before changing any toolchain versions.
################################################################################

BINUTILS_VERSION       := 2.40
BINUTILS_TARFILE       := binutils-$(BINUTILS_VERSION).tar.gz
BINUTILS_LOCAL_TARPATH := $(DOWNLOAD_DIR)/$(BINUTILS_TARFILE)
BINUTILS_SRC_DIR       := $(SRC_DIR)/binutils-$(BINUTILS_VERSION)
BINUTILS_BUILD_DIR     := $(BUILD_DIR)/binutils

GCC_VERSION            := 13.3.0
GCC_DIRNAME            := gcc-$(GCC_VERSION)
GCC_TARFILE            := gcc-$(GCC_VERSION).tar.gz
GCC_LOCAL_TARPATH      := $(DOWNLOAD_DIR)/$(GCC_TARFILE)
GCC_SRC_DIR            := $(SRC_DIR)/gcc-$(GCC_VERSION)
GCC_BUILD_DIR          := $(BUILD_DIR)/gcc

GDB_VERSION            := 15.1
GDB_TARFILE            := gdb-$(GDB_VERSION).tar.gz
GDB_LOCAL_TARPATH      := $(DOWNLOAD_DIR)/$(GDB_TARFILE)
GDB_SRC_DIR            := $(SRC_DIR)/gdb-$(GDB_VERSION)
GDB_BUILD_DIR          := $(BUILD_DIR)/gdb

GRUB_VERSION           := 2.06
GRUB_TARFILE           := grub-$(GRUB_VERSION).tar.gz
GRUB_LOCAL_TARPATH     := $(DOWNLOAD_DIR)/$(GRUB_TARFILE)
GRUB_SRC_DIR           := $(SRC_DIR)/grub-$(GRUB_VERSION)
GRUB_BUILD_DIR         := $(BUILD_DIR)/grub

all: \
	$(MARKERS)/binutils.install \
	$(MARKERS)/gcc.install \
	$(MARKERS)/gdb.install \
	$(MARKERS)/grub.install

clean:
	rm -rf $(PREFIX)

prepare:
	$(MKDIR) -p $(DOWNLOAD_DIR)
	$(MKDIR) -p $(SRC_DIR)
	$(MKDIR) -p $(BUILD_DIR)
	$(MKDIR) -p $(MARKERS)

.PHONY: all clean prepare

################################################################################
# Step 1. Download
################################################################################

$(MARKERS)/binutils.download: | prepare
	$(CURL) https://ftp.gnu.org/gnu/binutils/$(BINUTILS_TARFILE) -o $(BINUTILS_LOCAL_TARPATH)
	$(TOUCH) $@

$(MARKERS)/gcc.download: | prepare
	$(MKDIR) -p $(DOWNLOAD_DIR)
	$(CURL) https://ftp.gnu.org/gnu/gcc/$(GCC_DIRNAME)/$(GCC_TARFILE) -o $(GCC_LOCAL_TARPATH)
	$(TOUCH) $@

$(MARKERS)/gdb.download: | prepare
	$(MKDIR) -p $(DOWNLOAD_DIR)
	$(CURL) https://ftp.gnu.org/gnu/gdb/$(GDB_TARFILE) -o $(GDB_LOCAL_TARPATH)
	$(TOUCH) $@

$(MARKERS)/grub.download: | prepare
	$(MKDIR) -p $(DOWNLOAD_DIR)
	$(CURL) https://ftp.gnu.org/gnu/grub/$(GRUB_TARFILE) -o $(GRUB_LOCAL_TARPATH)
	$(TOUCH) $@

################################################################################
# Step 2. Extract
################################################################################

$(MARKERS)/binutils.extract: $(MARKERS)/binutils.download | prepare
	cd $(SRC_DIR) && $(RM) -rf $(BINUTILS_SRC_DIR) $(BINUTILS_BUILD_DIR)
	cd $(SRC_DIR) && $(TAR) -zxf $(BINUTILS_LOCAL_TARPATH)
	$(TOUCH) $@

$(MARKERS)/gcc.extract: $(MARKERS)/gcc.download | prepare
	cd $(SRC_DIR) && $(RM) -rf $(GCC_SRC_DIR) $(GCC_BUILD_DIR)
	cd $(SRC_DIR) && $(TAR) -zxf $(GCC_LOCAL_TARPATH)
	$(TOUCH) $@

$(MARKERS)/gdb.extract: $(MARKERS)/gdb.download | prepare
	cd $(SRC_DIR) && $(RM) -rf $(GDB_SRC_DIR) $(GDB_BUILD_DIR)
	cd $(SRC_DIR) && $(TAR) -zxf $(GDB_LOCAL_TARPATH)
	$(TOUCH) $@

$(MARKERS)/grub.extract: $(MARKERS)/grub.download | prepare
	cd $(SRC_DIR) && $(RM) -rf $(GRUB_SRC_DIR) $(GRUB_BUILD_DIR)
	cd $(SRC_DIR) && $(TAR) -zxf $(GRUB_LOCAL_TARPATH)
	$(TOUCH) $@

################################################################################
# Step 3. Configure
################################################################################

$(MARKERS)/binutils.configure: $(MARKERS)/binutils.extract | prepare
	$(MKDIR) -p $(BINUTILS_BUILD_DIR)
	cd $(BINUTILS_BUILD_DIR) && PATH=$(NEW_PATH) $(BINUTILS_SRC_DIR)/configure --target=$(TARGET) --prefix="$(PREFIX)" --with-sysroot --disable-nls --disable-werror
	$(TOUCH) $@

$(MARKERS)/gcc.configure: $(MARKERS)/gcc.extract $(MARKERS)/binutils.install | prepare
	$(MKDIR) -p $(GCC_BUILD_DIR)
	cd $(GCC_BUILD_DIR) && PATH=$(NEW_PATH) $(GCC_SRC_DIR)/configure --target=$(TARGET) --prefix="$(PREFIX)" --without-headers --disable-nls --enable-languages=c,c++
	$(TOUCH) $@

$(MARKERS)/gdb.configure: $(MARKERS)/gdb.extract | prepare
	$(MKDIR) -p $(GDB_BUILD_DIR)
	cd $(GDB_BUILD_DIR) && PATH=$(NEW_PATH) $(GDB_SRC_DIR)/configure --target=$(TARGET) --prefix="$(PREFIX)" --with-sysroot --disable-nls --disable-werror --with-expat
	$(TOUCH) $@

$(MARKERS)/grub.configure: $(MARKERS)/grub.extract $(MARKERS)/gcc.install $(MARKERS)/binutils.install | prepare
	$(MKDIR) -p $(GRUB_BUILD_DIR)
	cd $(GRUB_BUILD_DIR) && PATH=$(NEW_PATH) $(GRUB_SRC_DIR)/configure --disable-werror --target=$(TARGET) --prefix="$(PREFIX)"
	$(TOUCH) $@

################################################################################
# Step 4. Compile
################################################################################

$(MARKERS)/binutils.compile: $(MARKERS)/binutils.configure | prepare
	cd $(BINUTILS_BUILD_DIR) && PATH=$(NEW_PATH) $(MAKE) MAKEINFO=true
	$(TOUCH) $@

$(MARKERS)/gcc.compile: $(MARKERS)/gcc.configure | prepare
	cd $(GCC_BUILD_DIR) && PATH=$(NEW_PATH) $(MAKE) all-gcc all-target-libgcc 
	$(TOUCH) $@

$(MARKERS)/gdb.compile: $(MARKERS)/gdb.configure | prepare
	cd $(GDB_BUILD_DIR) && PATH=$(NEW_PATH) $(MAKE) all-gdb MAKEINFO=true
	$(TOUCH) $@

$(MARKERS)/grub.compile: $(MARKERS)/grub.configure | prepare
	cd $(GRUB_BUILD_DIR) && PATH=$(NEW_PATH) $(MAKE) all 
	$(TOUCH) $@

################################################################################
# Step 5. Install
################################################################################

$(MARKERS)/binutils.install: $(MARKERS)/binutils.compile | prepare
	cd $(BINUTILS_BUILD_DIR) && $(MAKE) install MAKEINFO=true
	$(TOUCH) $@

$(MARKERS)/gcc.install: $(MARKERS)/gcc.compile | prepare
	cd $(GCC_BUILD_DIR) && $(MAKE) install-gcc install-target-libgcc
	$(TOUCH) $@

$(MARKERS)/gdb.install: $(MARKERS)/gdb.compile | prepare
	cd $(GDB_BUILD_DIR) && $(MAKE) install-gdb MAKEINFO=true
	$(TOUCH) $@

$(MARKERS)/grub.install: $(MARKERS)/grub.compile | prepare
	cd $(GRUB_BUILD_DIR) && $(MAKE) install
	$(TOUCH) $@
