# Build 703 — Bionic FILE and sandbox-backed stdio

Date: 2026-12-01  
CI and ARMHF/QEMU: passed in [Actions run 46768924040](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46768924040).

## Added exports

The provider table grows from 452 to 489 entries with 37 exports:
- Bionic data symbols: `__sF`, `stdin`, `stdout`, `stderr`.
- Core streams: `fopen`, `fdopen`, `fclose`, `fflush`, `fread`, `fwrite`.
- Position and character/line I/O: `fseek`, `fseeko`, `ftell`, `ftello`, `fgets`, `fputs`, `fputc`, `getc`, `fgetc`, `ungetc`.
- Stream state and output: `feof`, `ferror`, `fileno`, `fprintf`, `vfprintf`, `printf`, `puts`, `putchar`.
- Formatting/scanning: `snprintf`, `vsnprintf`, `asprintf`, `vasprintf`, `sscanf`, `vsscanf`.
- Fortified stream APIs: `__fgets_chk`, `__fwrite_chk`, plus `setbuf`.

## ABI and implementation

New files:
- `source/TitanRuntime/include/titan_guest_stdio.h`
- `source/TitanRuntime/src/titan_guest_stdio.c`
- `source/TitanRuntime/src/titan_guest_stdio_test.c`

The module defines a separate Bionic ARM32 FILE object, not the host GLIBC `FILE`. Its layout is checked at compile time: 84 bytes, with explicit offsets for the Bionic fields. The `__sF` provider points to three Bionic-layout standard stream objects; `stdin`, `stdout`, and `stderr` are data-symbol addresses pointing to guest FILE pointers. No host GLIBC FILE pointer is passed to guest code or accepted from it.

File streams use the sandbox virtual-FD table for open, read, write, seek and close. Formatting and scanning functions that operate only on memory use host `vsnprintf`/`vsscanf`; stream formatting writes through the guest FD bridge. Streams are currently unbuffered, with a single-byte `ungetc` implementation.

## Validation

- Host tests passed for FILE data symbols, open/fdopen/close, read/write, seek/tell, fgets/fputs/fputc/getc/ungetc, stream state, formatted output, scanning and fortified fgets/fwrite.
- ARMHF compilation passed the 84-byte Bionic FILE static assertions.
- ARMHF/QEMU stdio tests passed.
- Provider table uniqueness/count test passed at 489 entries (capacity 512).
- Final R36S package assembly and validation passed.

Artifact `darklauncher-r36s-armhf`: ID `15551691994`, 154,079 bytes. Screenshot artifact ID `15551547313`. Both expire 2027-03-01.

## Remaining limits

This is a real but partial Bionic stdio implementation, not full libc. Streams are unbuffered; only one byte of pushback is supported. `fscanf`, wide-character stream functions (`fputwc`, `getwc`, `ungetwc`), process-backed `popen/pclose`, full locale state and other imports remain unresolved. The next build targets locale and wide-character conversion. EGL/GLES, ANativeWindow, AndroidBitmap, process/signals, FMOD and the real Android runtime are still pending.

No official Clash Royale ELF has been loaded/relocated as a complete app, and no game execution on the physical R36S has been confirmed. Launch remains blocked.
