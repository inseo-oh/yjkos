# YJK/OS

This is my 32-bit OS project, mostly targetting 386 x86 based PCs. I don't have real machines from the era to actually test with, but I do test my OS on both QEMU and 86Box. So it will _probably_ work.

## AI Disclaimer

I do use AI chatbots for developemnt, but only as a companion (i.e. this isn't a vibecoded OS). I do review code changes it makes before commiting to Git (yes they sometimes do stupid things and I have to correct them), though sometimes I miss some really bad ones and have to fix it afterwards.

Here's some example of what I use it for:

- Code refactoring
- Writing documentation comments
- **Helping** me implement a feature
- Difficult or error-prone tasks if I did it myself.
- Writing commit message (sometimes)

Other than above, I usually write the code myself, because this is **my** OS, not chatbot's.

## System requirements

- Intel 386 or later (only tested on 386DX, not 386SX)
- 5MiB of RAM
- Serial port(COM1)
- VGA card
- 3.5inch 1.44M floppy drive
- Legacy BIOS (though if this isn't the case your machine is probably too new anyway)

Note that OS may or may not boot on 486 or later. If it doesn't, check if cache memory can be disabled from the BIOS.

## Building

### Dependencies

- GNU Make(gmake) and Python3.
- Whatever needed to build GCC and Binutils (See [OSDev Wiki's GCC Cross Compiler](https://wiki.osdev.org/GCC_Cross-Compiler) article if you need help).

### Building

Run

```
> gmake
```

You can add `-j[number of jobs]` to arguments to speed up build process, depending on how much processor and memory you have.
Also note that this will also build cross compiler, and it will respect the `-j` option you passed. Cross compiler build can take anywhere from less than 5 minutes to multiple hours depending on host system, so it's _highly recommeded_ to use `-j`, especially for initial build.

See `docs/crosscc.md` for more advanced info.

**NOTE:** You will have to do full rebuild if you change compiler flags, by running `gmake clean` first.

To run the OS under QEMU:

```
> gmake run
```

- This will also build the OS before running, which includes relinking the kernel at very minimum that can take some time. You can run `support/tools/run.py` directly if you want to avoid rebuilding the OS.
- For 86Box config that this was tested on, see `docs/86box.md`
