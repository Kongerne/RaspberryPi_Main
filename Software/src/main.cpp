#include "IF_raspberry.h"

#include <Backend.h>

#include <functional>
#include <iostream>
#include <thread>

int main()
{
    D_queue queue;

    const int fd = IF_raspberry::openUart();
    if (fd < 0)
    {
        return 1;
    }

    D_RFID rfidSystem;
    IF_raspberry atmega(fd, queue, rfidSystem);
    Backend backend(8080, "0.0.0.0", queue, atmega);
    std::cout << "UART aaben - venter paa data..." << std::endl;

    std::thread httpThread(&Backend::httpThread, std::ref(backend), std::ref(queue));
    Packet packet{};
    while (true)
    {
        if (atmega.receiveDataPi(packet))
        {
            atmega.handlePacket(packet);
            backend.notifyDataAvailable();
        }
    }
}
