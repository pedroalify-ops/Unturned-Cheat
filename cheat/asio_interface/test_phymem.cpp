#include "phymem_driver.h"

int main() {
    std::cout << "[*] phymem test\n\n";
    
    PhyMemDriver drv;
    if (!drv.Initialize()) return 1;
    
    BYTE buf[16] = {0};
    if (drv.ReadPhysical(0x1000, buf, 16)) {
        std::cout << "[+] Read 0x1000: ";
        for (int i = 0; i < 16; i++) printf("%02X ", buf[i]);
        std::cout << std::endl;
    } else {
        std::cout << "[!] Read failed" << std::endl;
    }
    
    return 0;
}
