# Build 723 — Android 11 APEX/CAPEX extraction checkpoint

## What changed

The selective R36S Android 11 extractor previously searched for .apex and .capex packages but returned compressed-capex-needs-deapexer for every CAPEX. That meant compressed com.android.runtime and com.android.art payloads could not enter the Titan component candidate.

Build 723 now:

- safely unwraps the AOSP CAPEX original_apex member into a private temporary build directory;
- validates the inner APEX archive, requiring both apex_manifest.pb and apex_payload.img;
- streams payload extraction and verifies ZIP CRCs without using untrusted member paths as filesystem paths;
- detects ext4 or EROFS payload filesystems before mounting read-only;
- extracts only bin, lib, javalib, etc and framework from the APEX payload;
- preserves the normalized APEX package and its manifest/public key metadata in the build candidate;
- records exact source format, filesystem, sizes, extraction status and candidate paths in TITAN-COMPONENT-MANIFEST.json;
- adds CI tests for normal APEX, CAPEX unwrapping, malformed containers and overwrite protection.

No CAPEX/APEX payload or Android runtime file is included in the Dark Loader install ZIP.

## Why this is not yet a runnable Titan runtime

The Android 11 image is a source reference, not a kernel replacement. The candidate must still be booted as a coherent Android guest. Current gaps remain:

1. Confirm the actual ArkOS4Clone kernel selected on the user's R36S. Current ArkOS4Clone releases support both 4.4.189 and 5.10.252; the Android source reference is based on a different Android-oriented 5.10 kernel.
2. Verify Binder device access/UAPI, memfd or ashmem, namespaces, cgroups and memory on that exact host kernel.
3. Build the correct Android 11 Bionic private TCB/TLS layout and linker namespace against API 30; the existing API-29 TLS declarations are not a validated substitute.
4. Start Android init, Binder service manager, ART and Zygote, then execute a real DEX/JNI smoke test.
5. Implement only the framework services called by the official game.
6. Connect Mali EGL/GLES surfaces, touch/controller input, audio/FM0D and Wi-Fi/network.
7. Launch the unmodified official APK and reach real gameplay on the physical R36S.

The launcher readiness gate remains closed. This checkpoint does not claim that Clash Royale or Brawl Stars can run.
