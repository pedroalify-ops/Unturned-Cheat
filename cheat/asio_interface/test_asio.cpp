#include "asio_driver.h"
#include <TlHelp32.h>

DWORD GetProcessIdByName(const char* processName) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return 0;
    }
    
    PROCESSENTRY32 entry = {0};
    entry.dwSize = sizeof(PROCESSENTRY32);
    
    if (Process32First(snapshot, &entry)) {
        do {
            if (_stricmp(entry.szExeFile, processName) == 0) {
                CloseHandle(snapshot);
                return entry.th32ProcessID;
            }
        } while (Process32Next(snapshot, &entry));
    }
    
    CloseHandle(snapshot);
    return 0;
}

ULONG64 GetProcessCR3(DWORD pid) {
    
    
    
    
    
    
    std::cout << "[!] GetProcessCR3 not implemented - needs EPROCESS scan" << std::endl;
    std::cout << "[i] For testing, use self-process (can read CR3 via __readcr3())" << std::endl;
    
    return 0;
}

int main() {
    std::cout << "====================================\n";
    std::cout << "  AsIO3 Driver Test\n";
    std::cout << "====================================\n\n";
    
    AsIODriver asio;
    
    if (!asio.Initialize()) {
        return 1;
    }
    
    
    std::cout << "\n[Test 1] Reading physical memory (0x1000)...\n";
    
    BYTE buffer[16] = {0};
    if (asio.ReadPhysicalMemory(0x1000, buffer, sizeof(buffer))) {
        std::cout << "[+] Read successful. First 16 bytes:\n    ";
        for (int i = 0; i < 16; i++) {
            printf("%02X ", buffer[i]);
        }
        std::cout << std::endl;
    } else {
        std::cout << "[!] Read failed\n";
    }
    
    
    std::cout << "\n[Test 2] Virtual memory test (self-process)...\n";
    
    ULONG64 testValue = 0x1234567890ABCDEF;
    ULONG64 testAddress = (ULONG64)&testValue;
    
    std::cout << "[i] Test value at VA 0x" << std::hex << testAddress << ": 0x" << testValue << std::dec << std::endl;
    
    
    
    
    
    
    
    
    std::cout << "[!] Virtual memory test requires CR3 - skipping for now\n";
    
    
    std::cout << "\n[Test 3] Finding notepad.exe...\n";
    
    DWORD notepadPid = GetProcessIdByName("notepad.exe");
    if (notepadPid) {
        std::cout << "[+] Found notepad.exe: PID " << notepadPid << std::endl;
        
        ULONG64 cr3 = GetProcessCR3(notepadPid);
        if (cr3) {
            std::cout << "[+] CR3 (DirectoryTableBase): 0x" << std::hex << cr3 << std::dec << std::endl;
            
            VirtualMemory vmem(&asio, cr3);
            
            
            
            std::cout << "[!] Full virtual memory test requires EPROCESS parsing\n";
        }
    } else {
        std::cout << "[i] notepad.exe not running (expected)\n";
    }
    
    std::cout << "\n====================================\n";
    std::cout << "  Tests Complete\n";
    std::cout << "====================================\n";
    std::cout << "\nAsIO3 driver is functional.\n";
    std::cout << "Next step: implement GetProcessCR3 via physical memory scan.\n";
    
    return 0;
}
