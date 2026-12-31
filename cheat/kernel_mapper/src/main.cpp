#include "../include/mapper.h"

int main(int argc, char* argv[]) {
    std::cout << R"(
╦╔═╔═╗╦═╗╔╗╔╔═╗╦    ╔╦╗╔═╗╔═╗╔═╗╔═╗╦═╗
╠╩╗║╣ ╠╦╝║║║║╣ ║    ║║║╠═╣╠═╝╠═╝║╣ ╠╦╝
╩ ╩╚═╝╩╚═╝╚╝╚═╝╩═╝  ╩ ╩╩ ╩╩  ╩  ╚═╝╩╚═
    Manual Kernel Driver Mapper v1.0
    )" << std::endl;
    
    if (argc < 2) {
        std::cout << "Usage: mapper.exe <driver.sys>" << std::endl;
        std::cout << "\nExample:" << std::endl;
        std::cout << "  mapper.exe UnturnedKernel.sys" << std::endl;
        return 1;
    }
    
    const char* driverPath = argv[1];
    
    std::cout << "[*] Target driver: " << driverPath << std::endl;
    std::cout << "[*] Transport: Razer driver (signed)" << std::endl;
    std::cout << "\n";
    
    KernelMapper mapper;
    
    if (!mapper.Initialize()) {
        std::cerr << "\n[!] Make sure Razer driver is loaded:" << std::endl;
        std::cerr << "    sc create RzrIO type= kernel binPath= \"path\\to\\rzr.sys\"" << std::endl;
        std::cerr << "    sc start RzrIO" << std::endl;
        return 1;
    }
    
    if (!mapper.MapDriver(driverPath)) {
        std::cerr << "\n[!] Mapping failed" << std::endl;
        return 1;
    }
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "  MAPPING SUCCESSFUL" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "\nDriver is now running in kernel space." << std::endl;
    std::cout << "Base address: 0x" << std::hex << (ULONG64)mapper.GetMappedBase() << std::dec << std::endl;
    std::cout << "\nPress any key to keep driver loaded..." << std::endl;
    
    std::cin.get();
    
    return 0;
}
