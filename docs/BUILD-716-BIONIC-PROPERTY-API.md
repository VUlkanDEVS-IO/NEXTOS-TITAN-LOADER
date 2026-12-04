# Build 716 — Bionic system-property read API

- Extend the guest property provider from the legacy get/find pair to the read-only Bionic API used by native libraries: `__system_property_read`, `__system_property_serial`, `__system_property_area_serial` and `__system_property_read_callback`.
- Keep property records at stable addresses for the guest runtime lifetime; validate opaque handles before reading.
- Update per-property and area serials on mutations; snapshot callback data under the lock and invoke guest callbacks only after releasing the lock.
- Add ABI-typed host tests for lookup, missing values, readback, serial changes, callback delivery and provider-table capacity.

Limits:
- This is a guest-local read-only property area, not Android init's shared-memory property area.
- `__system_property_set`, property wait/notify, persistent property service, SELinux property contexts and Binder service-manager transactions are not implemented.
- Do not claim ART bootstrap or APK execution. The next stage must implement the actual property service/Binder contract or leave imports explicitly unresolved.
