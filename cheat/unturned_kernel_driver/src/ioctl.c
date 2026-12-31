#include "../include/driver.h"
#include "../include/cheat_logic.h"




 
NTSTATUS DispatchCreate(PDEVICE_OBJECT DeviceObject, PIRP Irp) {
    UNREFERENCED_PARAMETER(DeviceObject);
    
    DbgPrint("[UnturnedKernel] Handle opened\n");
    
    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    
    return STATUS_SUCCESS;
}




 
NTSTATUS DispatchClose(PDEVICE_OBJECT DeviceObject, PIRP Irp) {
    UNREFERENCED_PARAMETER(DeviceObject);
    
    DbgPrint("[UnturnedKernel] Handle closed\n");
    
    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    
    return STATUS_SUCCESS;
}





 
NTSTATUS DispatchDeviceControl(PDEVICE_OBJECT DeviceObject, PIRP Irp) {
    UNREFERENCED_PARAMETER(DeviceObject);
    
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    ULONG controlCode = stack->Parameters.DeviceIoControl.IoControlCode;
    PVOID inputBuffer = Irp->AssociatedIrp.SystemBuffer;
    PVOID outputBuffer = Irp->AssociatedIrp.SystemBuffer;
    ULONG inputLength = stack->Parameters.DeviceIoControl.InputBufferLength;
    ULONG outputLength = stack->Parameters.DeviceIoControl.OutputBufferLength;
    
    NTSTATUS status = STATUS_SUCCESS;
    ULONG bytesReturned = 0;
    
    
    if (!inputBuffer && inputLength > 0) {
        status = STATUS_INVALID_PARAMETER;
        goto Complete;
    }
    
    switch (controlCode) {
        case IOCTL_READ_MEMORY: {
            if (inputLength < sizeof(MEMORY_REQUEST) || outputLength < sizeof(MEMORY_REQUEST)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            PMEMORY_REQUEST req = (PMEMORY_REQUEST)inputBuffer;
            
            
            PVOID tempBuffer = BufferPoolAlloc(req->Size);
            if (!tempBuffer) {
                status = STATUS_INSUFFICIENT_RESOURCES;
                break;
            }
            
            status = KernelReadMemory(req->ProcessId, req->Address, tempBuffer, req->Size);
            
            if (NT_SUCCESS(status)) {
                
                RtlCopyMemory(req->Buffer, tempBuffer, req->Size);
                bytesReturned = sizeof(MEMORY_REQUEST);
            }
            
            BufferPoolFree(tempBuffer);
            break;
        }
        
        case IOCTL_WRITE_MEMORY: {
            if (inputLength < sizeof(MEMORY_REQUEST)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            PMEMORY_REQUEST req = (PMEMORY_REQUEST)inputBuffer;
            status = KernelWriteMemory(req->ProcessId, req->Address, req->Buffer, req->Size);
            break;
        }
        
        case IOCTL_GET_KPCR: {
            if (outputLength < sizeof(PVOID)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            
            PVOID kpcr = (PVOID)__readgsqword(0x18);
            RtlCopyMemory(outputBuffer, &kpcr, sizeof(PVOID));
            bytesReturned = sizeof(PVOID);
            break;
        }
        
        case IOCTL_GET_SYSCALL_TABLE: {
            if (outputLength < sizeof(PVOID)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            PVOID ssdt = GetSystemCallTable();
            if (!ssdt) {
                status = STATUS_NOT_FOUND;
                break;
            }
            
            RtlCopyMemory(outputBuffer, &ssdt, sizeof(PVOID));
            bytesReturned = sizeof(PVOID);
            break;
        }
        
        case IOCTL_GET_PROCESS_PID: {
            if (inputLength < sizeof(PROCESS_REQUEST) || outputLength < sizeof(PROCESS_REQUEST)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            PPROCESS_REQUEST req = (PPROCESS_REQUEST)inputBuffer;
            status = FindProcessByImageName(req->ImageName, &req->ProcessId);
            
            if (NT_SUCCESS(status)) {
                bytesReturned = sizeof(PROCESS_REQUEST);
            }
            break;
        }
        
        case IOCTL_OPEN_PROCESS: {
            if (inputLength < sizeof(PROCESS_REQUEST) || outputLength < sizeof(PROCESS_REQUEST)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            PPROCESS_REQUEST req = (PPROCESS_REQUEST)inputBuffer;
            status = OpenProcessByPid(req->ProcessId, &req->ProcessHandle);
            
            if (NT_SUCCESS(status)) {
                bytesReturned = sizeof(PROCESS_REQUEST);
            }
            break;
        }
        
        case IOCTL_INJECT_MEMORY: {
            if (inputLength < sizeof(INJECT_REQUEST)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            PINJECT_REQUEST req = (PINJECT_REQUEST)inputBuffer;
            
            
            PEPROCESS process = NULL;
            status = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)req->ProcessId, &process);
            if (!NT_SUCCESS(status)) {
                break;
            }
            
            
            status = KernelWriteMemory(req->ProcessId, req->Address, req->Buffer, req->Size);
            
            ObDereferenceObject(process);
            break;
        }
        
        case IOCTL_CREATE_THREAD: {
            if (inputLength < sizeof(THREAD_REQUEST) || outputLength < sizeof(THREAD_REQUEST)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            PTHREAD_REQUEST req = (PTHREAD_REQUEST)inputBuffer;
            
            
            PVOID createThreadEx = ResolveSyscallByName("NtCreateThreadEx");
            if (!createThreadEx) {
                status = STATUS_NOT_FOUND;
                break;
            }
            
            
            DbgPrint("[UnturnedKernel] Thread creation requested for PID %d at %p\n", 
                     req->ProcessId, req->StartAddress);
            req->ThreadHandle = (HANDLE)0xDEADBEEF; 
            bytesReturned = sizeof(THREAD_REQUEST);
            break;
        }
        
        case IOCTL_HIDE_DRIVER: {
            extern PDRIVER_OBJECT g_DriverObject;
            status = HideDriver(g_DriverObject);
            break;
        }
        
        case IOCTL_RESOLVE_SYSCALL: {
            if (inputLength < sizeof(SYSCALL_REQUEST) || outputLength < sizeof(SYSCALL_REQUEST)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            PSYSCALL_REQUEST req = (PSYSCALL_REQUEST)inputBuffer;
            req->Address = ResolveSyscallByName(req->FunctionName);
            
            if (!req->Address) {
                status = STATUS_NOT_FOUND;
            } else {
                bytesReturned = sizeof(SYSCALL_REQUEST);
            }
            break;
        }
        
        case IOCTL_SAFE_WRITE: {
            if (inputLength < sizeof(MEMORY_REQUEST)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            PMEMORY_REQUEST req = (PMEMORY_REQUEST)inputBuffer;
            status = SafeWriteMemory(req->ProcessId, req->Address, req->Buffer, req->Size);
            break;
        }
        
        case IOCTL_SCAN_SIGNATURE: {
            if (inputLength < sizeof(SIGNATURE_REQUEST) || outputLength < sizeof(SIGNATURE_REQUEST)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            PSIGNATURE_REQUEST req = (PSIGNATURE_REQUEST)inputBuffer;
            status = ScanSignature(
                req->ProcessId, 
                req->StartAddress, 
                req->ScanSize,
                req->Pattern,
                req->Mask,
                &req->ResultAddress
            );
            
            if (NT_SUCCESS(status)) {
                bytesReturned = sizeof(SIGNATURE_REQUEST);
            }
            break;
        }
        
        case IOCTL_GET_SHARED_MEMORY: {
            if (outputLength < sizeof(PVOID)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            extern PVOID g_SharedMemoryUserVa;
            if (!g_SharedMemoryUserVa) {
                status = STATUS_NOT_FOUND;
                break;
            }
            
            RtlCopyMemory(outputBuffer, &g_SharedMemoryUserVa, sizeof(PVOID));
            bytesReturned = sizeof(PVOID);
            break;
        }
        
        case IOCTL_SET_TARGET_GAME: {
            if (inputLength < sizeof(ULONG) + sizeof(ULONG64)) {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            
            ULONG pid = *(ULONG*)inputBuffer;
            ULONG64 base = *(ULONG64*)((PUCHAR)inputBuffer + sizeof(ULONG));
            
            status = SetTargetGame(pid, base);
            break;
        }
        
        case IOCTL_UPDATE_CHEAT: {
            status = UpdateCheatState();
            break;
        }
        
        default:
            DbgPrint("[UnturnedKernel] Unknown IOCTL: 0x%X\n", controlCode);
            status = STATUS_INVALID_DEVICE_REQUEST;
            break;
    }

Complete:
    Irp->IoStatus.Status = status;
    Irp->IoStatus.Information = bytesReturned;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    
    return status;
}
