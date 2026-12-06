////////////////////////////////////////////////////////////////////
// Copyright (C) Alexander Telyatnikov, Ivan Keliukh, Yegor Anchishkin, SKIF Software
// (1999-2013), Kiev, Ukraine
// All rights reserved
// This file was released under the GPLv2 on June 2015.
////////////////////////////////////////////////////////////////////
/*************************************************************************
*
* File: Close.cpp
*
* Module: UDF File System Driver (Kernel mode execution only)
*
* Description:
*   Contains code to handle the "Close" dispatch entry point.
*
*************************************************************************/

#include "udffs.h"

typedef NTSTATUS (*UDF_COMMON_DISPATCH_ROUTINE)(PIRP_CONTEXT IrpContext, PIRP Irp);

static NTSTATUS
UDFDispatchIrp(PDEVICE_OBJECT DeviceObject,
               PIRP Irp,
               UDF_COMMON_DISPATCH_ROUTINE Operation);

static NTSTATUS
UDFDispatchRead(PIRP_CONTEXT IrpContext, PIRP Irp);

static NTSTATUS
UDFDispatchWrite(PIRP_CONTEXT IrpContext, PIRP Irp);

static NTSTATUS
UDFDispatchWorkerClose(PIRP_CONTEXT IrpContext, PIRP Irp);

static NTSTATUS
UDFDispatchWorkerPnp(PIRP_CONTEXT IrpContext, PIRP Irp);

static UDF_COMMON_DISPATCH_ROUTINE UdfWorkerDispatchTable[IRP_MJ_MAXIMUM_FUNCTION + 1];

_IRQL_requires_max_(APC_LEVEL) static NTSTATUS
UDFDispatchIrp(_In_ PDEVICE_OBJECT DeviceObject,
               _Inout_ PIRP Irp,
               UDF_COMMON_DISPATCH_ROUTINE Operation)

/*++

Routine Description:

    This is the driver entry to all of the Fsd dispatch points.

    Conceptually the Io routine will call this routine on all requests
    to the file system.  We case on the type of request and invoke the
    correct handler for this type of request.  There is an exception filter
    to catch any exceptions in the CDFS code as well as the CDFS process
    exception routine.

    This routine allocates and initializes the IrpContext for this request as
    well as updating the top-level thread context as necessary.  We may loop
    in this routine if we need to retry the request for any reason.  The
    status code STATUS_CANT_WAIT is used to indicate this.  Suppose the disk
    in the drive has changed.  An Fsd request will proceed normally until it
    recognizes this condition.  STATUS_VERIFY_REQUIRED is raised at that point
    and the exception code will handle the verify and either return
    STATUS_CANT_WAIT or STATUS_PENDING depending on whether the request was
    posted.

Arguments:

    DeviceObject - Supplies the volume device object for this request

    Irp - Supplies the Irp being processed

Return Value:

    NTSTATUS - The FSD status for the IRP

--*/

{
    struct THREAD_CONTEXT ThreadContext = {0};
    PIRP_CONTEXT IrpContext = NULL;
    BOOLEAN Wait;

#ifdef UDF_SANITY
    PVOID PreviousTopLevel;
#endif

    NTSTATUS Status;

#if DBG

    KIRQL SaveIrql = KeGetCurrentIrql();

#endif

    ASSERT_OPTIONAL_IRP(Irp);

    UNREFERENCED_PARAMETER(DeviceObject);

    FsRtlEnterFileSystem();

#ifdef UDF_SANITY
    PreviousTopLevel = IoGetTopLevelIrp();
#endif

    // Loop until this request has been completed or posted.

    do
    {

        // Use a try-except to handle the exception cases.

        _SEH2_TRY
        {

            // If the IrpContext is NULL then this is the first pass through
            // this loop.

            if (IrpContext == NULL)
            {

                // Decide if this request is waitable an allocate the IrpContext.
                // If the file object in the stack location is NULL then this
                // is a mount which is always waitable.  Otherwise we look at
                // the file object flags.

                if (IoGetCurrentIrpStackLocation(Irp)->FileObject == NULL)
                {

                    Wait = TRUE;
                }
                else
                {

                    Wait = CanFsdWait(Irp);
                }

                IrpContext = UDFCreateIrpContext(Irp, Wait);
                if (IrpContext == NULL)
                {
                    Irp->IoStatus.Information = 0;
                    ExRaiseStatus(STATUS_INSUFFICIENT_RESOURCES);
                }

                // Update the thread context information.

                UDFSetThreadContext(IrpContext, &ThreadContext);

#ifdef UDF_SANITY
                NT_ASSERT(SafeNodeType(IrpContext->TopLevel) == UDF_NODE_TYPE_IRP_CONTEXT);
#endif

                // Otherwise cleanup the IrpContext for the retry.
            }
            else
            {

                // Set the MORE_PROCESSING flag to make sure the IrpContext
                // isn't inadvertently deleted here.  Then cleanup the
                // IrpContext to perform the retry.

                SetFlag(IrpContext->Flags, IRP_CONTEXT_FLAG_MORE_PROCESSING);
                UDFCleanupIrpContext(IrpContext, FALSE);
            }

            Status = Operation(IrpContext, Irp);
        }
        _SEH2_EXCEPT(UDFExceptionFilter(IrpContext, _SEH2_GetExceptionInformation()))
        {

            Status = UDFProcessException(IrpContext, Irp, _SEH2_GetExceptionCode());
        }
        _SEH2_END;

    } while (Status == STATUS_CANT_WAIT);

#ifdef UDF_SANITY
    NT_ASSERT((PreviousTopLevel == IoGetTopLevelIrp()));
#endif

    FsRtlExitFileSystem();

    NT_ASSERT(SaveIrql == KeGetCurrentIrql());

    return Status;
}

static NTSTATUS
UDFDispatchRead(PIRP_CONTEXT IrpContext, PIRP Irp)
{
    if (FlagOn(IrpContext->MinorFunction, IRP_MN_COMPLETE))
    {
        return UDFCompleteMdl(IrpContext, Irp);
    }

    return UDFCommonRead(IrpContext, Irp);
}

static NTSTATUS
UDFDispatchWrite(PIRP_CONTEXT IrpContext, PIRP Irp)
{
    if (FlagOn(IrpContext->MinorFunction, IRP_MN_COMPLETE))
    {
        return UDFCompleteMdl(IrpContext, Irp);
    }

    return UDFCommonWrite(IrpContext, Irp);
}

static NTSTATUS
UDFDispatchWorkerClose(PIRP_CONTEXT IrpContext, PIRP Irp)
{
    UNREFERENCED_PARAMETER(IrpContext);
    UNREFERENCED_PARAMETER(Irp);

    NT_ASSERT(FALSE);
    return STATUS_SUCCESS;
}

static NTSTATUS
UDFDispatchWorkerPnp(PIRP_CONTEXT IrpContext, PIRP Irp)
{
    NT_ASSERT(FALSE);
    return UDFCommonPnp(IrpContext, Irp);
}

#define UDF_DEFINE_MAJOR_DISPATCH(Name, Operation)                                              \
    static NTSTATUS NTAPI Name(PDEVICE_OBJECT DeviceObject, PIRP Irp)                            \
    {                                                                                            \
        return UDFDispatchIrp(DeviceObject, Irp, Operation);                                    \
    }

UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchCreate, UDFCommonCreate)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchClose, UDFCommonClose)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchReadEntry, UDFDispatchRead)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchWriteEntry, UDFDispatchWrite)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchQueryInformation, UDFCommonQueryInfo)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchSetInformation, UDFCommonSetInfo)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchFlushBuffers, UDFCommonFlush)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchQueryVolumeInformation, UDFCommonQueryVolInfo)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchSetVolumeInformation, UDFCommonSetVolInfo)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchDirectoryControl, UDFCommonDirControl)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchFileSystemControl, UDFCommonFsControl)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchDeviceControl, UDFCommonDevControl)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchLockControl, UDFCommonLockControl)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchCleanup, UDFCommonCleanup)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchPnp, UDFCommonPnp)
UDF_DEFINE_MAJOR_DISPATCH(UDFDispatchShutdown, UDFCommonShutdown)

#undef UDF_DEFINE_MAJOR_DISPATCH

VOID
UDFInitializeDispatchTable(PDRIVER_OBJECT DriverObject)
{
    RtlZeroMemory(UdfWorkerDispatchTable, sizeof(UdfWorkerDispatchTable));

    UdfWorkerDispatchTable[IRP_MJ_CREATE] = UDFCommonCreate;
    UdfWorkerDispatchTable[IRP_MJ_CLOSE] = UDFDispatchWorkerClose;
    UdfWorkerDispatchTable[IRP_MJ_READ] = UDFCommonRead;
    UdfWorkerDispatchTable[IRP_MJ_WRITE] = UDFCommonWrite;
    UdfWorkerDispatchTable[IRP_MJ_QUERY_INFORMATION] = UDFCommonQueryInfo;
    UdfWorkerDispatchTable[IRP_MJ_SET_INFORMATION] = UDFCommonSetInfo;
    UdfWorkerDispatchTable[IRP_MJ_FLUSH_BUFFERS] = UDFCommonFlush;
    UdfWorkerDispatchTable[IRP_MJ_QUERY_VOLUME_INFORMATION] = UDFCommonQueryVolInfo;
    UdfWorkerDispatchTable[IRP_MJ_SET_VOLUME_INFORMATION] = UDFCommonSetVolInfo;
    UdfWorkerDispatchTable[IRP_MJ_DIRECTORY_CONTROL] = UDFCommonDirControl;
    UdfWorkerDispatchTable[IRP_MJ_FILE_SYSTEM_CONTROL] = UDFCommonFsControl;
    UdfWorkerDispatchTable[IRP_MJ_DEVICE_CONTROL] = UDFCommonDevControl;
    UdfWorkerDispatchTable[IRP_MJ_LOCK_CONTROL] = UDFCommonLockControl;
    UdfWorkerDispatchTable[IRP_MJ_CLEANUP] = UDFCommonCleanup;
    UdfWorkerDispatchTable[IRP_MJ_PNP] = UDFDispatchWorkerPnp;
    UdfWorkerDispatchTable[IRP_MJ_SHUTDOWN] = UDFCommonShutdown;

    DriverObject->MajorFunction[IRP_MJ_CREATE] = UDFDispatchCreate;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = UDFDispatchClose;
    DriverObject->MajorFunction[IRP_MJ_READ] = UDFDispatchReadEntry;
    DriverObject->MajorFunction[IRP_MJ_WRITE] = UDFDispatchWriteEntry;
    DriverObject->MajorFunction[IRP_MJ_QUERY_INFORMATION] = UDFDispatchQueryInformation;
    DriverObject->MajorFunction[IRP_MJ_SET_INFORMATION] = UDFDispatchSetInformation;
    DriverObject->MajorFunction[IRP_MJ_FLUSH_BUFFERS] = UDFDispatchFlushBuffers;
    DriverObject->MajorFunction[IRP_MJ_QUERY_VOLUME_INFORMATION] =
        UDFDispatchQueryVolumeInformation;
    DriverObject->MajorFunction[IRP_MJ_SET_VOLUME_INFORMATION] =
        UDFDispatchSetVolumeInformation;
    DriverObject->MajorFunction[IRP_MJ_DIRECTORY_CONTROL] = UDFDispatchDirectoryControl;
    DriverObject->MajorFunction[IRP_MJ_FILE_SYSTEM_CONTROL] = UDFDispatchFileSystemControl;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = UDFDispatchDeviceControl;
    DriverObject->MajorFunction[IRP_MJ_LOCK_CONTROL] = UDFDispatchLockControl;
    DriverObject->MajorFunction[IRP_MJ_CLEANUP] = UDFDispatchCleanup;
    DriverObject->MajorFunction[IRP_MJ_PNP] = UDFDispatchPnp;
    DriverObject->MajorFunction[IRP_MJ_SHUTDOWN] = UDFDispatchShutdown;
}

NTSTATUS
UDFDispatchWorkerOperation(PIRP_CONTEXT IrpContext, PIRP Irp)
{
    UDF_COMMON_DISPATCH_ROUTINE Operation;
    NTSTATUS Status;

    if (IrpContext->MajorFunction > IRP_MJ_MAXIMUM_FUNCTION)
    {
        Operation = NULL;
    }
    else
    {
        Operation = UdfWorkerDispatchTable[IrpContext->MajorFunction];
    }

    if (Operation == NULL)
    {
        Status = STATUS_INVALID_DEVICE_REQUEST;
        UDFCompleteRequest(IrpContext, Irp, Status);
        return Status;
    }

    return Operation(IrpContext, Irp);
}
