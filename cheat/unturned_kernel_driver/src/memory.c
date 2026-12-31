#include "../include/driver.h"


static ULONG g_PoolTagIndex = 0;
static ULONG g_PoolTags[] = { 'eliF', 'ldM', 'prI', 'mldr', 'PAG ' };
#define POOL_TAG_COUNT (sizeof(g_PoolTags) / sizeof(ULONG))





 
PVOID BufferPoolAlloc(SIZE_T Size) {
    if (Size == 0 || Size > 0x100000) { 
        return NULL;
    }
    
    ULONG tag = g_PoolTags[g_PoolTagIndex];
    g_PoolTagIndex = (g_PoolTagIndex + 1) % POOL_TAG_COUNT;
    
    
    PVOID buffer = ExAllocatePool2(POOL_FLAG_NON_PAGED, Size, tag);
    
    if (!buffer) {
        
        buffer = ExAllocatePoolWithTag(NonPagedPool, Size, tag);
    }
    
    if (buffer) {
        RtlZeroMemory(buffer, Size);
    }
    
    return buffer;
}



 
VOID BufferPoolFree(PVOID Buffer) {
    if (Buffer) {
        ExFreePool(Buffer);
    }
}




 
NTSTATUS KernelReadMemory(ULONG ProcessId, PVOID Address, PVOID Buffer, SIZE_T Size) {
    if (!Address || !Buffer || Size == 0) {
        return STATUS_INVALID_PARAMETER;
    }
    
    PEPROCESS sourceProcess = NULL;
    PEPROCESS targetProcess = NULL;
    NTSTATUS status = STATUS_SUCCESS;
    
    
    sourceProcess = PsGetCurrentProcess();
    
    
    status = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)ProcessId, &targetProcess);
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] PsLookupProcessByProcessId failed: 0x%X\n", status);
        return status;
    }
    
    
    KAPC_STATE apcState;
    KeStackAttachProcess(targetProcess, &apcState);
    
    
    if (!MmIsAddressValid(Address)) {
        DbgPrint("[UnturnedKernel] Invalid source address: %p\n", Address);
        status = STATUS_ACCESS_VIOLATION;
        goto Cleanup;
    }
    
    
    __try {
        SIZE_T bytesRead = 0;
        status = MmCopyVirtualMemory(
            targetProcess,
            Address,
            sourceProcess,
            Buffer,
            Size,
            KernelMode,
            &bytesRead
        );
        
        if (!NT_SUCCESS(status)) {
            DbgPrint("[UnturnedKernel] MmCopyVirtualMemory read failed: 0x%X\n", status);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        status = STATUS_ACCESS_VIOLATION;
        DbgPrint("[UnturnedKernel] Exception during read at %p\n", Address);
    }

Cleanup:
    KeUnstackDetachProcess(&apcState);
    ObDereferenceObject(targetProcess);
    
    return status;
}




 
NTSTATUS KernelWriteMemory(ULONG ProcessId, PVOID Address, PVOID Buffer, SIZE_T Size) {
    if (!Address || !Buffer || Size == 0) {
        return STATUS_INVALID_PARAMETER;
    }
    
    PEPROCESS sourceProcess = NULL;
    PEPROCESS targetProcess = NULL;
    NTSTATUS status = STATUS_SUCCESS;
    
    sourceProcess = PsGetCurrentProcess();
    
    status = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)ProcessId, &targetProcess);
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] PsLookupProcessByProcessId failed: 0x%X\n", status);
        return status;
    }
    
    KAPC_STATE apcState;
    KeStackAttachProcess(targetProcess, &apcState);
    
    if (!MmIsAddressValid(Address)) {
        DbgPrint("[UnturnedKernel] Invalid target address: %p\n", Address);
        status = STATUS_ACCESS_VIOLATION;
        goto Cleanup;
    }
    
    __try {
        SIZE_T bytesWritten = 0;
        status = MmCopyVirtualMemory(
            sourceProcess,
            Buffer,
            targetProcess,
            Address,
            Size,
            KernelMode,
            &bytesWritten
        );
        
        if (!NT_SUCCESS(status)) {
            DbgPrint("[UnturnedKernel] MmCopyVirtualMemory write failed: 0x%X\n", status);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        status = STATUS_ACCESS_VIOLATION;
        DbgPrint("[UnturnedKernel] Exception during write at %p\n", Address);
    }

Cleanup:
    KeUnstackDetachProcess(&apcState);
    ObDereferenceObject(targetProcess);
    
    return status;
}





 
NTSTATUS SafeWriteMemory(ULONG ProcessId, PVOID Address, PVOID Buffer, SIZE_T Size) {
    if (!Address || !Buffer || Size == 0) {
        return STATUS_INVALID_PARAMETER;
    }
    
    PEPROCESS targetProcess = NULL;
    NTSTATUS status = STATUS_SUCCESS;
    PMDL mdl = NULL;
    PVOID mappedAddress = NULL;
    
    status = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)ProcessId, &targetProcess);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    
    KAPC_STATE apcState;
    KeStackAttachProcess(targetProcess, &apcState);
    
    __try {
        
        mdl = IoAllocateMdl(Address, (ULONG)Size, FALSE, FALSE, NULL);
        if (!mdl) {
            status = STATUS_INSUFFICIENT_RESOURCES;
            __leave;
        }
        
        
        MmProbeAndLockPages(mdl, KernelMode, IoReadAccess);
        
        
        mappedAddress = MmMapLockedPagesSpecifyCache(
            mdl,
            KernelMode,
            MmNonCached,
            NULL,
            FALSE,
            NormalPagePriority
        );
        
        if (!mappedAddress) {
            status = STATUS_NONE_MAPPED;
            MmUnlockPages(mdl);
            __leave;
        }
        
        
        RtlCopyMemory(mappedAddress, Buffer, Size);
        
        
        KeFlushIoBuffers(mdl, TRUE, TRUE);
        
        
        MmUnmapLockedPages(mappedAddress, mdl);
        MmUnlockPages(mdl);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        status = STATUS_ACCESS_VIOLATION;
        DbgPrint("[UnturnedKernel] Exception during MDL write at %p\n", Address);
    }
    
    if (mdl) {
        IoFreeMdl(mdl);
    }
    
    KeUnstackDetachProcess(&apcState);
    ObDereferenceObject(targetProcess);
    
    return status;
}
