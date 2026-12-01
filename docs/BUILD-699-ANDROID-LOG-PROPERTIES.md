# Build 699 — Android logging and Bionic system properties

Date: 2026-12-01  
CI: [Build 699 — Actions](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46763894900) — passed.

## Added guest exports

The Titan platform table grows from 422 to 425 exports:

- `__android_log_vprint`: accepts the Android priority, tag, format string and `va_list`; formats through a copied argument list and routes the resulting message through the existing guest Android log writer.
- `__system_property_get`: returns the value length and copies the configured property value; absent properties return zero and an empty output buffer.
- `__system_property_find`: returns a stable opaque pointer for a configured property, or null when absent.

## Property database

New files:
- `source/TitanRuntime/include/titan_guest_properties.h`
- `source/TitanRuntime/src/titan_guest_properties.c`
- `source/TitanRuntime/src/titan_guest_properties_test.c`

The bounded database supports 128 records, 31-character property names and 91-character values (terminators excluded). Names are validated, duplicate initialization entries are rejected, updates preserve the record address, and access is protected by an atomic lock.

The runtime must call `titan_guest_properties_init` or `titan_guest_properties_set` with values from its actual environment/profile before starting the guest application. The provider deliberately does not fabricate `ro.build.*`, device model, SDK, fingerprint or other Android properties. Until a real property source is connected, the database is empty and lookups correctly report properties as absent.

## Validation

- Host property provider self-test passed.
- Host platform provider test passed, including `__android_log_vprint`, `__system_property_get` and `__system_property_find`.
- ARMHF cross-compilation passed.
- ARMHF/QEMU platform provider tests passed; the emitted table contained exactly 425 unique non-null exports.
- DarkLauncher screenshot generation, ZIP assembly and package validation passed.
- Artifact `darklauncher-r36s-armhf`: ID `15547972911`, 107,489 bytes; screenshots artifact ID `15547684122`. Retention until 2027-03-01.

## Limits

The logging sink currently writes to the host stderr stream; this is not a complete Android logd/logcat service. The property provider currently implements the two APIs observed as unresolved in the current XAPK audit; it does not yet implement the full Bionic property-area protocol, callbacks, waits or serial APIs.

No official ELF has been relocated and no APK has been executed. Android property-source integration, remaining Bionic/NDK APIs, C++ ABI, ART/Framework, Binder, EGL/GLES, audio/input and physical R36S validation remain pending. The launcher continues to block game launch.
