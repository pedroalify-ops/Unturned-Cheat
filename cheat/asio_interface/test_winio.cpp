#include "winio_driver.h"

int main() {
    WinIoDriver w;
    if(!w.Init()) return 1;
    
    BYTE buf[16]={0};
    if(w.ReadPhys(0x1000, buf, 16)) {
        std::cout << "[+] Read: ";
        for(int i=0;i<16;i++) printf("%02X ", buf[i]);
        std::cout << "\n";
    } else std::cout << "[!] Read failed\n";
    return 0;
}
