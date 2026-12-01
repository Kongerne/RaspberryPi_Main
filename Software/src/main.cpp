#include "IF_raspberry.h"

int main() {
    int fd = IF_raspberry::openUart();   // bruger /dev/serial0
    if (fd < 0) return 1;

    IF_raspberry atmega(fd);
    std::cout << "UART aaben - venter paa data..." << std::endl;

    Packet p{};
    while (true) {
        if (atmega.receiveDataPi(p)) {
            atmega.handlePacket(p);
        } //else {
           // std::cerr << "Ingen data modtaget (timeout)" << std::endl;
        //}
    }
}