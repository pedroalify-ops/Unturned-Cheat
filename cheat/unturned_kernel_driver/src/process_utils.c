#include "../include/driver.h"


typedef struct _SYSTEM_PROCESS_INFORMATION {
    ULONG NextEntryOffset;
    ULONG NumberOfThreads;
    BYTE Reserved1[48];
    UNICODE_STRING ImageName;
    KPRIORITY BasePriority;
    HANDLE UniqueProcessId;
    PVOID Reserved2;
    ULONG HandleCount;
    ULONG SessionId;
    PVOID Reserved3;
    SIZE_T PeakVirtualSize;
    SIZE_T VirtualSize;
    ULONG Reserved4;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    
} SYSTEM_PROCESS_INFORMATION, *PSYSTEM_PROCESS_INFORMATION;

typedef enum _SYSTEM_INFORMATION_CLASS {
    SystemBasicInformation = 0,
    SystemProcessInformation = 5,
    SystemModuleInformation = 11,
    
} SYSTEM_INFORMATION_CLASS;


extern NTSTATUS ZwQuerySystemInformation(
    SYSTEM_INFORMATION_CLASS SystemInformationClass,
    PVOID SystemInformation,
    ULONG SystemInformationLength,
    PULONG ReturnLength
);




 
NTSTATUS FindProcessByImageName(CONST CHAR* ImageName, PULONG ProcessId) {
    if (!ImageName || !ProcessId) {
        return STATUS_INVALID_PARAMETER;
    }
    
    *ProcessId = 0;
    
    
    ANSI_STRING ansiName;
    UNICODE_STRING unicodeName;
    RtlInitAnsiString(&ansiName, ImageName);
    
    NTSTATUS status = RtlAnsiStringToUnicodeString(&unicodeName, &ansiName, TRUE);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    
    
    ULONG bufferSize = 0;
    ZwQuerySystemInformation(SystemProcessInformation, NULL, 0, &bufferSize);
    
    if (bufferSize == 0) {
        bufferSize = 1024 * 1024; 
    }
    
    PVOID buffer = BufferPoolAlloc(bufferSize);
    if (!buffer) {
        RtlFreeUnicodeString(&unicodeName);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    
    
    status = ZwQuerySystemInformation(
        SystemProcessInformation,
        buffer,
        bufferSize,
        &bufferSize
    );
    
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] ZwQuerySystemInformation failed: 0x%X\n", status);
        BufferPoolFree(buffer);
        RtlFreeUnicodeString(&unicodeName);
        return status;
    }
    
    
    PSYSTEM_PROCESS_INFORMATION processInfo = (PSYSTEM_PROCESS_INFORMATION)buffer;
    
    while (TRUE) {
        if (processInfo->ImageName.Buffer && processInfo->ImageName.Length > 0) {
            
            if (RtlEqualUnicodeString(&processInfo->ImageName, &unicodeName, TRUE)) {
                *ProcessId = (ULONG)(ULONG_PTR)processInfo->UniqueProcessId;
                DbgPrint("[UnturnedKernel] Found process %s with PID %d\n", ImageName, *ProcessId);
                status = STATUS_SUCCESS;
                break;
            }
        }
        
        if (processInfo->NextEntryOffset == 0) {
            status = STATUS_NOT_FOUND;
            break;
        }
        
        processInfo = (PSYSTEM_PROCESS_INFORMATION)((PUCHAR)processInfo + processInfo->NextEntryOffset);
    }
    
    BufferPoolFree(buffer);
    RtlFreeUnicodeString(&unicodeName);
    
    return status;
}



 
NTSTATUS OpenProcessByPid(ULONG ProcessId, PHANDLE ProcessHandle) {
    if (!ProcessHandle) {
        return STATUS_INVALID_PARAMETER;
    }
    
    PEPROCESS process = NULL;
    NTSTATUS status = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)ProcessId, &process);
    
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] PsLookupProcessByProcessId failed: 0x%X\n", status);
        return status;
    }
    
    
    status = ObOpenObjectByPointer(
        process,
        OBJ_KERNEL_HANDLE,
        NULL,
        PROCESS_ALL_ACCESS,
        *PsProcessType,
        KernelMode,
        ProcessHandle
    );
    
    ObDereferenceObject(process);
    
    if (NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] Opened process %d, handle: %p\n", ProcessId, *ProcessHandle);
    }
    
    return status;
}




 
PVOID GetProcessPEB(PEPROCESS Process) {
    if (!Process) {
        return NULL;
    }
    
    
    
    
    
    
    typedef PVOID (*PsGetProcessPebFunc)(PEPROCESS);
    
    UNICODE_STRING funcName;
    RtlInitUnicodeString(&funcName, L"PsGetProcessPeb");
    
    PsGetProcessPebFunc psGetProcessPeb = (PsGetProcessPebFunc)MmGetSystemRoutineAddress(&funcName);
    
    if (psGetProcessPeb) {
        return psGetProcessPeb(Process);
    }
    
    
    PVOID peb = *(PVOID*)((PUCHAR)Process + 0x550);
    
    return peb;
}
