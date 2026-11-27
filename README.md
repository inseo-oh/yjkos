# YJK/OS

## so.. what the hell is this?

This is my 32-bit OS project, mostly targetting mid to late-90s x86 based PCs. I don't have real machines from the era to actually test with, but I do test my OS on both QEMU and 86Box. So it will _probably_ work.

## System requirements

- PCI 2.0 or later
- PCI IDE controller
- Intel Pentium(original) or later
- 16MiB of RAM(I may decrease this down to 8 in the future)
- VESA compabible graphics card
- Legacy BIOS (though if this isn't the case your machine is probably too new anyway)
- **Ability to boot from CD-ROM**.

## Building

### Dependencies

- GNU Make(gmake) and Python3.
- Whatever needed to build GCC and Binutils (See [OSDev Wiki's GCC Cross Compiler](https://wiki.osdev.org/GCC_Cross-Compiler) article if you need help).
- xorriso (Needed by grub-mkrescue)
- qemu-system-i386 and/or 86Box if you want to run it
  - NOTE: If you are running under WSL2, bundled script will find and use Windows QEMU, instead of Linux QEMU. (Set `YJK_PENGUINQEMU` environment variable to 1 to disable this behavior)
- sfdisk and kpartx (Needed to create the HDD image)

### Building

Run

```
> gmake
```

You can add `-j[number of jobs]` to arguments to speed up build process, depending on how much processor and memory you have.
Also note that this will also build cross compiler, and it will respect the `-j` option you passed. Cross compiler build can take anywhere from less than 5 minutes to multiple hours depending on host system, so it's _highly recommeded_ to use `-j`, especially for initial build.

See `docs/CrossCompiler.md` for more advanced info.

**NOTE:** You will have to do full rebuild if you change compiler flags, by running `gmake clean` first.

And you also need a HDD image (Root permissions are required):

```
> sudo support/tools/makehd.py
```

If you want to also copy your own files to the HDD image, create `customrootfs` at the project root and copy files to there, before running the command.

To run the OS under QEMU:

```
> gmake run
```

- This will also build the OS before running, which includes relinking the kernel at very minimum that can take some time. You can run `support/tools/run.py` directly if you want to avoid rebuilding the OS.
- For more advanced options when launching, see `docs/Debug.md` (These still apply if you direcly launch via `run.py` script)
- For 86Box config that this was tested on, see `docs/86BoxConfig.md`

# NOTES

- Assembly source files are formatted using this extension. [https://marketplace.visualstudio.com/items?itemName=unitMeasure.x86-asm-formatter] (I know this is for Intel x86 syntax and I use AT&T one - there wasn't another option I could find)
