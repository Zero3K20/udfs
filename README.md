# UDFS for ReactOS

This repository contains the UDFS kernel filesystem driver from the
`copilot/udfs-for-reactos` branch of
[Zero3K20/reactos](https://github.com/Zero3K20/reactos), at commit
`11ccb6a5482fa7641f7a4185074195414fc8c7fa`.

The driver is located at
`/home/runner/work/udfs/udfs/drivers/filesystems/udfs`. The FastFAT-based
rewrite is incremental: the filesystem front end now registers separate
handlers for each supported IRP major function and routes posted requests
through an operation table, following FastFAT's dispatch structure. The
existing UDF format engine remains in place to preserve the UDF-specific
volume parsing, allocation, metadata, and read/write behavior.

The current revision limits are UDF 2.60 for reads and UDF 2.50 for writes.
This dispatch refactor is only the first architectural step; the UDF format
engine, FCB/VCB lifecycle, and cache/I/O integration have not yet been
reworked around FastFAT.

The driver is built as part of a complete ReactOS source tree, using the
project's existing CMake build system. The module CMake file depends on
ReactOS build functions and kernel headers, so this source-only repository is
not independently buildable.

The imported UDFS sources are licensed under GPLv2. See [COPYING](COPYING).
