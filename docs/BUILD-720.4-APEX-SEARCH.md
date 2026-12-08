# Build 720.4 — locate ART/Bionic APEX and framework JARs

The first successful extraction showed 497 ARM32 ELF files and app_process32, but no ART runtime APEX, Bionic/runtime APEX or core-oj/core-libart JARs. The Bionic symlinks in system/lib target /apex/com.android.runtime, so the candidate is incomplete.

This revision searches both mounted system and vendor partitions recursively for the selected Android 11 APEX package names, including compressed .capex markers, and copies only framework/library/permissions roots from product and system_ext. It still excludes system apps, priv-apps, SystemUI, Settings and the Android home screen.

The next candidate manifest will list the exact paths searched and any APEX payloads found. A compressed CAPEX is identified but not treated as extracted until a proper deapexer step is available.
