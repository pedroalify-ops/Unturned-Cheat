#include "../include/driver.h"


static PVOID g_SystemCallTable = NULL;


typedef struct _SYSCALL_ENTRY {
    ULONG Offset;  
} SYSCALL_ENTRY, *PSYSCALL_ENTRY;





 
PVOID GetSystemCallTable(VOID) {
    if (g_SystemCallTable) {
        return g_SystemCallTable;
    }
    
    
    UNICODE_STRING funcName;
    RtlInitUnicodeString(&funcName, L"KeServiceDescriptorTable");
    
    PVOID keServiceDescriptorTable = MmGetSystemRoutineAddress(&funcName);
    if (keServiceDescriptorTable) {
        
        g_SystemCallTable = *(PVOID*)keServiceDescriptorTable;
        DbgPrint("[UnturnedKernel] SSDT resolved via KeServiceDescriptorTable: %p\n", g_SystemCallTable);
        return g_SystemCallTable;
    }
    
    
    
    
    DbgPrint("[UnturnedKernel] Failed to resolve SSDT\n");
    
    return NULL;
}



 
NTSTATUS InitializeSyscalls(VOID) {
    PVOID ssdt = GetSystemCallTable();
    if (!ssdt) {
        return STATUS_NOT_FOUND;
    }
    
    DbgPrint("[UnturnedKernel] Syscalls initialized, SSDT at %p\n", ssdt);
    return STATUS_SUCCESS;
}






 
PVOID ResolveSyscallByName(CONST CHAR* FunctionName) {
    if (!FunctionName) {
        return NULL;
    }
    
    
    ANSI_STRING ansiName;
    UNICODE_STRING unicodeName;
    
    RtlInitAnsiString(&ansiName, FunctionName);
    
    NTSTATUS status = RtlAnsiStringToUnicodeString(&unicodeName, &ansiName, TRUE);
    if (!NT_SUCCESS(status)) {
        return NULL;
    }
    
    PVOID address = MmGetSystemRoutineAddress(&unicodeName);
    
    RtlFreeUnicodeString(&unicodeName);
    
    if (address) {
        DbgPrint("[UnturnedKernel] Resolved %s -> %p\n", FunctionName, address);
    } else {
        DbgPrint("[UnturnedKernel] Failed to resolve %s\n", FunctionName);
    }
    
    return address;
}





 


NTSTATUS SyscallReadVirtualMemory(
    HANDLE ProcessHandle,
    PVOID BaseAddress,
    PVOID Buffer,
    SIZE_T NumberOfBytesToRead,
    PSIZE_T NumberOfBytesRead
) {
    
    
    return ZwReadVirtualMemory(
        ProcessHandle,
        BaseAddress,
        Buffer,
        NumberOfBytesToRead,
        NumberOfBytesRead
    );
}




