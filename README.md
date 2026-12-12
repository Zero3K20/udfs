# UDFS for ReactOS

This repository contains the UDFS kernel filesystem driver from the
`copilot/udfs-for-reactos` branch of
[Zero3K20/reactos](https://github.com/Zero3K20/reactos), at commit
`11ccb6a5482fa7641f7a4185074195414fc8c7fa`.

The driver is located at
`/home/runner/work/udfs/udfs/drivers/filesystems/udfs`. Its FastFAT-based
conversion now adapts FastFAT-style dispatch, FCB/file-lock, cache, resource,
and worker-queue patterns while retaining UDF-specific volume parsing,
allocation, metadata, and on-disk I/O.

The current revision limits are UDF 2.60 for reads and UDF 2.50 for writes.
The conversion remains incomplete: durable metadata-allocation rollback,
global allocation ownership, staged/legacy allocation consolidation,
paging-write/COW synchronization, and volume rundown still need work. The
nonblocking paging-write/COW transition gate is enabled in the default build;
it defers paging writes while transitions are active and reposts them after
the current resources are released.
Guarded FastFAT-style fast-I/O and asynchronous paths remain disabled by
default.

The supplied Phase 119 validation archive reports 115 host regression
harnesses passing. These tests and structural checks do not replace a ReactOS
kernel build, live-volume disk-integrity tests, or concurrency and crash
testing; none has been performed in this source-only checkout.

The driver is built as part of a complete ReactOS source tree, using the
project's existing CMake build system. The module CMake file depends on
ReactOS build functions and kernel headers, so this source-only repository is
not independently buildable.

The imported UDFS sources are licensed under GPLv2. See [COPYING](COPYING).
