#include "../include/driver.h"
#include <fltKernel.h>


static PFLT_FILTER g_FilterHandle = NULL;


PDRIVER_OBJECT g_DriverObject = NULL;




 
FLT_PREOP_CALLBACK_STATUS PrefetchPreWrite(
    PFLT_CALLBACK_DATA Data,
    PCFLT_RELATED_OBJECTS FltObjects,
    PVOID* CompletionContext
) {
    UNREFERENCED_PARAMETER(FltObjects);
    UNREFERENCED_PARAMETER(CompletionContext);
    
    if (Data->Iopb->MajorFunction != IRP_MJ_WRITE) {
        return FLT_PREOP_SUCCESS_NO_CALLBACK;
    }
    
    
    PFLT_FILE_NAME_INFORMATION nameInfo = NULL;
    NTSTATUS status = FltGetFileNameInformation(
        Data,
        FLT_FILE_NAME_NORMALIZED | FLT_FILE_NAME_QUERY_DEFAULT,
        &nameInfo
    );
    
    if (NT_SUCCESS(status)) {
        status = FltParseFileNameInformation(nameInfo);
        
        if (NT_SUCCESS(status)) {
            UNICODE_STRING prefetchPath;
            RtlInitUnicodeString(&prefetchPath, L"\\Windows\\Prefetch\\");
            
            
            if (wcsstr(nameInfo->Name.Buffer, prefetchPath.Buffer)) {
                DbgPrint("[UnturnedKernel] Blocked write to Prefetch: %wZ\n", &nameInfo->Name);
                FltReleaseFileNameInformation(nameInfo);
                
                
                Data->IoStatus.Status = STATUS_ACCESS_DENIED;
                Data->IoStatus.Information = 0;
                return FLT_PREOP_COMPLETE;
            }
        }
        
        FltReleaseFileNameInformation(nameInfo);
    }
    
    return FLT_PREOP_SUCCESS_NO_CALLBACK;
}


CONST FLT_OPERATION_REGISTRATION Callbacks[] = {
    {
        IRP_MJ_WRITE,
        0,
        PrefetchPreWrite,
        NULL
    },
    { IRP_MJ_OPERATION_END }
};


CONST FLT_REGISTRATION FilterRegistration = {
    sizeof(FLT_REGISTRATION),
    FLT_REGISTRATION_VERSION,
    0,
    NULL,
    Callbacks,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL
};




 
NTSTATUS InitializeEvasion(PDRIVER_OBJECT DriverObject) {
    g_DriverObject = DriverObject;
    
    
    NTSTATUS status = FltRegisterFilter(
        DriverObject,
        &FilterRegistration,
        &g_FilterHandle
    );
    
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] FltRegisterFilter failed: 0x%X\n", status);
        return status;
    }
    
    
    status = FltStartFiltering(g_FilterHandle);
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] FltStartFiltering failed: 0x%X\n", status);
        FltUnregisterFilter(g_FilterHandle);
        g_FilterHandle = NULL;
        return status;
    }
    
    DbgPrint("[UnturnedKernel] Minifilter active - Prefetch blocking enabled\n");
    
    return STATUS_SUCCESS;
}







 
NTSTATUS HideDriver(PDRIVER_OBJECT DriverObject) {
    if (!DriverObject) {
        return STATUS_INVALID_PARAMETER;
    }
    
    
    
    typedef struct _LDR_DATA_TABLE_ENTRY {
        LIST_ENTRY InLoadOrderLinks;
        LIST_ENTRY InMemoryOrderLinks;
        LIST_ENTRY InInitializationOrderLinks;
        PVOID DllBase;
        PVOID EntryPoint;
        ULONG SizeOfImage;
        UNICODE_STRING FullDllName;
        UNICODE_STRING BaseDllName;
        
    } LDR_DATA_TABLE_ENTRY, *PLDR_DATA_TABLE_ENTRY;
    
    __try {
        PLDR_DATA_TABLE_ENTRY ldrEntry = (PLDR_DATA_TABLE_ENTRY)DriverObject->DriverSection;
        
        if (!MmIsAddressValid(ldrEntry)) {
            DbgPrint("[UnturnedKernel] Invalid LDR entry\n");
            return STATUS_UNSUCCESSFUL;
        }
        
        
        if (ldrEntry->InLoadOrderLinks.Flink && ldrEntry->InLoadOrderLinks.Blink) {
            ldrEntry->InLoadOrderLinks.Flink->Blink = ldrEntry->InLoadOrderLinks.Blink;
            ldrEntry->InLoadOrderLinks.Blink->Flink = ldrEntry->InLoadOrderLinks.Flink;
            
            
            ldrEntry->InLoadOrderLinks.Flink = &ldrEntry->InLoadOrderLinks;
            ldrEntry->InLoadOrderLinks.Blink = &ldrEntry->InLoadOrderLinks;
        }
        
        DbgPrint("[UnturnedKernel] Driver hidden via DKOM\n");
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        DbgPrint("[UnturnedKernel] Exception during DKOM\n");
        return STATUS_UNSUCCESSFUL;
    }
    
    return STATUS_SUCCESS;
}



 
VOID CleanupEvasion(VOID) {
    if (g_FilterHandle) {
        FltUnregisterFilter(g_FilterHandle);
        g_FilterHandle = NULL;
        DbgPrint("[UnturnedKernel] Minifilter unregistered\n");
    }
}
