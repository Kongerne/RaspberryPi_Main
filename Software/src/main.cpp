#include "IF_raspberry.h"
#include "RuntimeLog.h"

#include <Backend.h>

#include <chrono>
#include <functional>
#include <iostream>
#include <thread>

int main()
{
    RuntimeLog::info("startup", "Runtime log file: " + RuntimeLog::filePath());
    RuntimeLog::info("startup", "Starting Raspberry Pi backend");
    D_queue queue;

    const int fd = IF_raspberry::openUart();
    if (fd < 0)
    {
        RuntimeLog::error("startup", "Failed to open UART device");
        return 1;
    }

    RuntimeLog::info("uart", "UART device opened");
    D_RFID rfidSystem;
    IF_raspberry atmega(fd, queue, rfidSystem);
    Backend backend(8080, "0.0.0.0", queue, atmega);
    //std::cout << "UART aaben - venter paa data..." << std::endl;

    std::thread httpThread(&Backend::httpThread, std::ref(backend), std::ref(queue));
    RuntimeLog::info("startup", "UART event loop started");
    auto nextHeartbeat = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    constexpr auto slowOperationThreshold = std::chrono::milliseconds(250);
    Packet packet{};
    while (true)
    {
        auto operationStarted = std::chrono::steady_clock::now();
        const bool received = atmega.receiveDataPi(packet);
        auto operationDuration = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - operationStarted);
        if (operationDuration > slowOperationThreshold)
        {
            RuntimeLog::warning(
                "main",
                "UART receiveDataPi blocked duration_ms=" +
                    std::to_string(operationDuration.count()));
        }

        if (received)
        {
            operationStarted = std::chrono::steady_clock::now();
            atmega.handlePacket(packet);
            operationDuration = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - operationStarted);
            if (operationDuration > slowOperationThreshold)
            {
                RuntimeLog::warning(
                    "main",
                    "handlePacket blocked duration_ms=" +
                        std::to_string(operationDuration.count()));
            }

            operationStarted = std::chrono::steady_clock::now();
            backend.notifyDataAvailable();
            operationDuration = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - operationStarted);
            if (operationDuration > slowOperationThreshold)
            {
                RuntimeLog::warning(
                    "main",
                    "notifyDataAvailable blocked duration_ms=" +
                        std::to_string(operationDuration.count()));
            }
        }

        const auto now = std::chrono::steady_clock::now();
        if (now >= nextHeartbeat)
        {
            RuntimeLog::info("uart", "UART receive loop is alive");
            nextHeartbeat = now + std::chrono::seconds(30);
        }
    }
}
