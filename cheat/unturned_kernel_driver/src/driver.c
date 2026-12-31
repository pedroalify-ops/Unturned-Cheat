#include "../include/driver.h"
#include "../include/cheat_logic.h"


PDEVICE_OBJECT g_DeviceObject = NULL;
UNICODE_STRING g_DeviceName = RTL_CONSTANT_STRING(DEVICE_NAME);
UNICODE_STRING g_SymlinkName = RTL_CONSTANT_STRING(SYMLINK_NAME);


VOID DriverUnload(PDRIVER_OBJECT DriverObject);






 
NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath) {
    UNREFERENCED_PARAMETER(RegistryPath);
    
    NTSTATUS status = STATUS_SUCCESS;
    
    DbgPrint("[UnturnedKernel] DriverEntry called - Ring 0 activated\n");
    
    
    status = IoCreateDevice(
        DriverObject,
        0,
        &g_DeviceName,
        FILE_DEVICE_UNKNOWN,
        FILE_DEVICE_SECURE_OPEN,
        FALSE,
        &g_DeviceObject
    );
    
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] IoCreateDevice failed: 0x%X\n", status);
        return status;
    }
    
    DbgPrint("[UnturnedKernel] Device created at %p\n", g_DeviceObject);
    
    
    status = IoCreateSymbolicLink(&g_SymlinkName, &g_DeviceName);
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] IoCreateSymbolicLink failed: 0x%X\n", status);
        IoDeleteDevice(g_DeviceObject);
        return status;
    }
    
    DbgPrint("[UnturnedKernel] Symlink created\n");
    
    
    DriverObject->MajorFunction[IRP_MJ_CREATE] = DispatchCreate;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = DispatchClose;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = DispatchDeviceControl;
    DriverObject->DriverUnload = DriverUnload;
    
    
    status = InitializeSyscalls();
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] InitializeSyscalls failed: 0x%X\n", status);
        IoDeleteSymbolicLink(&g_SymlinkName);
        IoDeleteDevice(g_DeviceObject);
        return status;
    }
    
    DbgPrint("[UnturnedKernel] Syscalls resolved\n");
    
    
    status = InitializeEvasion(DriverObject);
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] InitializeEvasion failed: 0x%X (continuing anyway)\n", status);
        
    }
    
    
    status = InitializeCheatLogic();
    if (!NT_SUCCESS(status)) {
        DbgPrint("[UnturnedKernel] InitializeCheatLogic failed: 0x%X\n", status);
        CleanupEvasion();
        IoDeleteSymbolicLink(&g_SymlinkName);
        IoDeleteDevice(g_DeviceObject);
        return status;
    }
    
    DbgPrint("[UnturnedKernel] Driver loaded successfully - Ready for IOCTLs\n");
    
    return STATUS_SUCCESS;
}





 
VOID DriverUnload(PDRIVER_OBJECT DriverObject) {
    UNREFERENCED_PARAMETER(DriverObject);
    
    DbgPrint("[UnturnedKernel] DriverUnload called - Cleaning up\n");
    
    
    CleanupCheatLogic();
    
    
    CleanupEvasion();
    
    
    IoDeleteSymbolicLink(&g_SymlinkName);
    DbgPrint("[UnturnedKernel] Symlink deleted\n");
    
    
    if (g_DeviceObject) {
        IoDeleteDevice(g_DeviceObject);
        DbgPrint("[UnturnedKernel] Device deleted\n");
    }
    
    DbgPrint("[UnturnedKernel] Driver unloaded cleanly\n");
}
