# YJK/OS

This is my 32-bit OS project, mostly targetting 386 x86 based PCs. I don't have real machines from the era to actually test with, but I do test my OS on both QEMU and 86Box. So it will _probably_ work.

## AI Disclaimer

I do use AI chatbots for developemnt, but only as a companion (i.e. this isn't a vibecoded OS). I do review code changes it makes before commiting to Git (yes they sometimes do stupid things and I have to correct them), though sometimes I miss some really bad ones and have to fix it afterwards.

Here's some example of what I use it for:

- Code refactoring
- **Helping** me implement a feature
- Difficult or error-prone tasks if I did it myself.
- Writing commit message (sometimes)

Other than above, I usually write the code myself, because this is **my** OS, not chatbot's.

## System requirements

- Intel 386 or later (only tested on 386DX, not 386SX)
- 1MiB of RAM
- Serial port(COM1)
- VGA card
- 3.5inch 1.44M floppy drive
- Legacy BIOS (though if this isn't the case your machine is probably too new anyway)

Note that OS may or may not boot on 486 or later. If it doesn't, check if cache memory can be disabled from the BIOS.

## Building

### Dependencies

- CMake 3.27 or later and GNU Make (`gmake`).
- `mtools` for creating disk images (`mformat`, `mcopy`, and `mpartition`).
- QEMU (`qemu-system-i386`) to run the OS.
- Whatever needed to build GCC, Binutils, and GDB. See [OSDev Wiki's GCC Cross Compiler](https://wiki.osdev.org/GCC_Cross-Compiler) article if you need help).

### Building

```
> ./build.sh
```

The default build creates the bootable floppy image at `build/YJKOS_i386.img`. To create the hard disk image separately, run `cmake --build build --target harddisk`.

This also builds cross-toolchain if necessary. For more information about the cross-toolchain, see `docs/crosscc.md`.

**NOTE:** You will have to do full rebuild if you change compiler flags, by removing the build directory and configuring again.

To run the OS under QEMU:

```
> cmake --build build --target run
```

- This builds the OS and disk images before starting QEMU.
- For 86Box config that this was tested on, see `docs/86box.md`
