#include "../include/driver.h"




 
BOOLEAN ComparePattern(CONST UCHAR* Data, CONST UCHAR* Pattern, CONST CHAR* Mask) {
    for (; *Mask; ++Mask, ++Data, ++Pattern) {
        if (*Mask == 'x' && *Data != *Pattern) {
            return FALSE;
        }
    }
    return TRUE;
}





 
NTSTATUS ScanSignature(
    ULONG ProcessId,
    PVOID StartAddress,
    SIZE_T ScanSize,
    CONST UCHAR* Pattern,
    CONST CHAR* Mask,
    PVOID* ResultAddress
) {
    if (!Pattern || !Mask || !ResultAddress || ScanSize == 0) {
        return STATUS_INVALID_PARAMETER;
    }
    
    *ResultAddress = NULL;
    
    PEPROCESS process = NULL;
    NTSTATUS status = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)ProcessId, &process);
    
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] PsLookupProcessByProcessId failed: 0x%X\n", status);
        return status;
    }
    
    
    SIZE_T patternLength = strlen(Mask);
    SIZE_T chunkSize = 4096; 
    PVOID scanBuffer = BufferPoolAlloc(chunkSize);
    
    if (!scanBuffer) {
        ObDereferenceObject(process);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    
    KAPC_STATE apcState;
    KeStackAttachProcess(process, &apcState);
    
    __try {
        PUCHAR currentAddress = (PUCHAR)StartAddress;
        PUCHAR endAddress = currentAddress + ScanSize;
        
        while (currentAddress < endAddress) {
            SIZE_T bytesToScan = min(chunkSize, (SIZE_T)(endAddress - currentAddress));
            
            
            if (!MmIsAddressValid(currentAddress)) {
                currentAddress += bytesToScan;
                continue;
            }
            
            
            SIZE_T bytesRead = 0;
            status = MmCopyVirtualMemory(
                process,
                currentAddress,
                PsGetCurrentProcess(),
                scanBuffer,
                bytesToScan,
                KernelMode,
                &bytesRead
            );
            
            if (!NT_SUCCESS(status) || bytesRead == 0) {
                currentAddress += bytesToScan;
                continue;
            }
            
            
            for (SIZE_T i = 0; i < bytesRead - patternLength; i++) {
                if (ComparePattern((PUCHAR)scanBuffer + i, Pattern, Mask)) {
                    *ResultAddress = (PVOID)(currentAddress + i);
                    DbgPrint("[UnturnedKernel] Pattern found at %p\n", *ResultAddress);
                    status = STATUS_SUCCESS;
                    goto Cleanup;
                }
            }
            
            currentAddress += bytesToScan;
        }
        
        status = STATUS_NOT_FOUND;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        status = STATUS_ACCESS_VIOLATION;
        DbgPrint("[UnturnedKernel] Exception during signature scan\n");
    }

Cleanup:
    KeUnstackDetachProcess(&apcState);
    BufferPoolFree(scanBuffer);
    ObDereferenceObject(process);
    
    return status;
}







 
PVOID ResolveRIPRelative(PVOID InstructionAddress, ULONG InstructionLength, LONG Displacement) {
    if (!InstructionAddress) {
        return NULL;
    }
    
    
    PUCHAR nextInstruction = (PUCHAR)InstructionAddress + InstructionLength;
    PUCHAR effectiveAddress = nextInstruction + Displacement;
    
    return (PVOID)effectiveAddress;
}
