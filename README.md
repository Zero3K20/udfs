# UDFS for ReactOS

This repository contains the UDFS kernel filesystem driver from the
`copilot/udfs-for-reactos` branch of
[Zero3K20/reactos](https://github.com/Zero3K20/reactos), at commit
`11ccb6a5482fa7641f7a4185074195414fc8c7fa`.

The driver is located at
`/home/runner/work/udfs/udfs/drivers/filesystems/udfs`. It follows the
ReactOS filesystem-driver model used by FastFAT, including IRP major-function
and Fast I/O dispatch tables, while retaining UDFS-specific volume parsing,
allocation, and metadata handling.

The driver is built as part of a complete ReactOS source tree, using the
project's existing CMake build system. The module CMake file depends on
ReactOS build functions and kernel headers, so this source-only repository is
not independently buildable.

The imported UDFS sources are licensed under GPLv2. See [COPYING](COPYING).
