# so_util unresolved-import counter patch

The upstream NextOS/KOTOR so_resolve() prints unresolved symbols but returns
zero even when imports are missing. The Titan loader must stop before finalizing
a module that has unresolved relocations.

Apply 0001-so-util-unresolved-import-count.patch to the local
partyhard-upstream/ports/kotor-nextos/upstream checkout before linking the
Titan loader. The patch adds so_unresolved_import_count(), resets the count
for each module resolution, and increments it for every import not found in
the NextOS table or process symbol scope.

The corresponding declaration is also present in
TitanRuntime/include/nextos_so_util_api.h.

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]