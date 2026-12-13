# Repository Guidelines

## Project Structure

YJK/OS is a 32-bit x86 operating system targeting 386-era PCs. Shared C++ interfaces live in `include/`; kernel code is in `src_krnl/`, userspace in `src_user/yjkos/`, and boot stages in `src_boot/`. The shared toolbox implementation is in `src_tbox/`. Build support and linker scripts are under `support/`, hardware and cross-compiler notes are in `docs/`, and third-party code is kept in `thirdparty/` directories. Build output goes to `out/`; do not edit generated files there. No dedicated test directory or test framework is present.

## Build and Run

- `make` builds the kernel and userspace, creates a floppy image, and formats eligible source files with `clang-format`.
- `make kernel` builds the kernel and userspace and checks the kernel image format.
- `make user-yjkos` builds the userspace program.
- `make run` builds a floppy image and runs it in QEMU (`qemu-system-i386`).
- After a successful build, run `doxygen Doxyfile` to generate HTML documentation in `out/doxygen/html`.
- `make clean` removes kernel build output and `out/`.
- `make fmt` applies the repository's `.clang-format` rules to C and C++ files, excluding generated and third-party trees.

The first build may compile the cross-toolchain. Use `make -jN` to build in parallel. After changing compiler flags, run `make clean` before rebuilding.

## Style and Naming

Use four spaces for indentation. Follow `.clang-format` (LLVM-derived, unlimited column width); do not reformat third-party code. Keep declarations in the owning namespace and use names such as `BITMAP` inside `tb`, without repeating the namespace name in a `TB_` identifier prefix. Avoid repeating a namespace block within one file. Put one blank line after every namespace opening and before its closing brace. Headers use `.hh`, C++ implementation files use `.cc`, and architecture-specific i386 code belongs under `hal/i386/`.

Keep one-line Doxygen comments on one line. For any Doxygen comment spanning multiple lines, put `/**` alone on its opening line and start the description on the following line.

When a function needs to release resources on failure, funnel failure paths through a single `out` label and centralize cleanup there instead of repeating `delete` or equivalent cleanup at each return. Do not mix `goto out` with intermediate `return` statements in the same function; use one control-flow style consistently.

Keep namespace paths to at most two components. Flatten subsystem namespaces into prefixed names inside the owning namespace, for example `krnl::hal::console_write` and `krnl::hal::io_out8`, instead of adding a nested namespace.

Keep declarations from distinct subsystem namespaces in separate headers. Do not add umbrella headers; update existing includes to reference the specific headers they need.

## Testing and Validation

There is no automated test suite in the repository. For kernel or boot changes, build with `make kernel`; use `make run` for an end-to-end QEMU boot when appropriate. After the build, run `doxygen Doxyfile` and fix reported warnings or errors before considering documentation work complete. Mention which build targets, Doxygen results, or emulator configurations you checked in the change description. The README and `docs/86box.md` describe supported manual emulator workflows.

## Commits and Pull Requests

Recent commits use short, lowercase, imperative summaries, often with a component prefix, for example `user/term: fix flush() hang` or `tbox: remove remaining tb_ prefix`. Keep commits focused and use that pattern. Pull requests should explain the behavior change and affected components, list build or emulator validation, link a related issue when available, and include boot logs or screenshots when they clarify a visible change.
