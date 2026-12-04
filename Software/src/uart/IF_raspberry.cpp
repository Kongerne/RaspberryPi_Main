#include "IF_raspberry.h"
#include "RuntimeLog.h"

#include <cerrno>
#include <cstring>
#include <string>

namespace
{
constexpr uint8_t MAX_RFID_UID_LENGTH = 7;

std::string rfidToString(const uint8_t* data, uint8_t length)
{
    constexpr char hexDigits[] = "0123456789ABCDEF";
    std::string rfid;
    rfid.reserve(length * 2);
    
    for (uint8_t i = 0; i < length; ++i)
    {
        rfid.push_back(hexDigits[data[i] >> 4]);
        rfid.push_back(hexDigits[data[i] & 0x0F]);
    }

    return rfid;
}
}

// Åbner UART'en og sætter den til rå binær tilstand.
// Uden dette ville Linux behandle bytes som tekst (ændre linjeskift, ekko'e
// tilbage osv.) og ødelægge de binære pakker.
int IF_raspberry::openUart(const char* device) {
    int fd = open(device, O_RDWR | O_NOCTTY);
    if (fd < 0) {
        perror("Kunne ikke aabne UART");
        RuntimeLog::error("uart", "Could not open UART device");
        return -1;
    }

    termios tty{};
    if (tcgetattr(fd, &tty) != 0) {
        perror("tcgetattr");
        RuntimeLog::error("uart", "tcgetattr failed");
        close(fd);
        return -1;
    }

    cfmakeraw(&tty);                  // Rå tilstand: 8 bit, ingen tekstbehandling, intet ekko

    /*MIDLERTIDIG TEST
    */
    //cfsetispeed(&tty, B1200);
    //cfsetospeed(&tty, B1200);         // Baudrate ind  (skal matche ATmega)

    cfsetispeed(&tty, B9600);         // Baudrate ind  (skal matche ATmega)
    cfsetospeed(&tty, B9600);         // Baudrate ud   (skal matche ATmega)
    tty.c_cflag |= (CLOCAL | CREAD);  // Ignorer modem-linjer, aktiver modtager
    tty.c_cflag &= ~CSTOPB;           // 1 stopbit

    // Timeout: read() returnerer 0 efter 0,1 sekund uden data i stedet for at hænge.
    // VTIME er i tiendedele sekunder.
    tty.c_cc[VMIN]  = 0;
    tty.c_cc[VTIME] = 1;

    tcflush(fd, TCIOFLUSH);           // Tøm gamle bytes i bufferne

    if (tcsetattr(fd, TCSAFLUSH, &tty) != 0) {
        perror("tcsetattr");
        RuntimeLog::error("uart", "tcsetattr failed");
        close(fd);
        return -1;
    }
    return fd;
}


bool IF_raspberry::writeBytesUnlocked(const uint8_t* bytes, size_t length) {
    size_t written = 0;
    while (written < length) {
        const ssize_t result = write(
            uartFileDescriptor, bytes + written, length - written);
        if (result < 0 && errno == EINTR) {
            continue;
        }
        if (result <= 0) {
            std::cerr << "UART write failed: " << (result == 0 ? "no progress" : strerror(errno))
                      << std::endl;
            RuntimeLog::error(
                "uart",
                std::string("UART write failed: ") +
                    (result == 0 ? "no progress" : strerror(errno)));
            return false;
        }
        written += static_cast<size_t>(result);
    }
    return true;
}

//assigner argument som læste byte via reference
// Returnerer sand, hvis en byte blev læst. Falsk ved timeout.
bool IF_raspberry::readPhysicalByte(uint8_t &byte) {
    while (true) {
        const ssize_t bytesRead = read(uartFileDescriptor, &byte, 1);
        if (bytesRead == 1) {
            return true;
        }
        if (bytesRead < 0 && errno == EINTR) {
            continue;
        }
        return false;
    }
}

//til at beregne checksum
uint8_t IF_raspberry::calculateChecksum(uint8_t cmd, uint8_t len, const uint8_t* data) {
    //Loop til at beregne Checksum som sum af alle bytes - Til sikkerhedstjek ved modtagelse.
    uint8_t checkSum = cmd + len;
    for (uint8_t i = 0; i < len; i++) {
        checkSum += data[i];
    }
    return checkSum;
}

uint16_t IF_raspberry::calculateCrc16(
    uint8_t command, const uint8_t* data, uint8_t length) const {
    uint16_t crc = 0xFFFF;
    const auto addByte = [&crc](uint8_t byte) {
        crc ^= static_cast<uint16_t>(byte) << 8;
        for (uint8_t bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000) != 0
                ? static_cast<uint16_t>((crc << 1) ^ 0x1021)
                : static_cast<uint16_t>(crc << 1);
        }
    };

    addByte(command);
    for (uint8_t i = 0; i < length; ++i) {
        addByte(data[i]);
    }
    return crc;
}


// Fælles funktion til at samle og sende data via UART
// Pakkeformat: Startbyte, CMD, LEN, DATA, CHECKSUM
bool IF_raspberry::writePacketUnlocked(
    uint8_t system, uint8_t subCmd, const uint8_t* data, uint8_t len) {

    // Fejltjek
    if (data == nullptr && len > 0) {
        std::cerr << "Invalid data pointer" << std::endl;
        RuntimeLog::error("uart", "Rejected packet with null payload");
        return false;
    }
    if (subCmd > 0x0F) {
        std::cerr << "subCmd out of range" << std::endl;
        RuntimeLog::error("uart", "Rejected packet with invalid sub-command");
        return false;
    }
    if (len > MAX_DATA_LENGTH) {
        std::cerr << "Data too long" << std::endl;
        RuntimeLog::error("uart", "Rejected packet with oversized payload");
        return false;
    }

    const uint8_t cmdField = (system & 0xF0) | (subCmd & 0x0F);
    std::array<uint8_t, MAX_DATA_LENGTH + 4> packet{};
    packet[0] = START_BYTE;
    packet[1] = cmdField;
    packet[2] = len;
    for (uint8_t i = 0; i < len; i++) {
        packet[3 + i] = data[i];
    }
    packet[3 + len] = calculateChecksum(cmdField, len, data);
    return writeBytesUnlocked(packet.data(), static_cast<size_t>(len) + 4);
}

bool IF_raspberry::sendDataPi(
    uint8_t system, uint8_t subCmd, const uint8_t* data, uint8_t len) {
    std::lock_guard<std::mutex> lock(writeMutex_);
    return writePacketUnlocked(system, subCmd, data, len);
}

IF_raspberry::CommandResult IF_raspberry::sendCommandPi(
    uint8_t system, uint8_t subCmd, std::chrono::milliseconds timeout) {
    std::unique_lock<std::mutex> commandLock(commandMutex_);
    const auto started = std::chrono::steady_clock::now();

    const uint16_t commandId = nextCommandId_++;
    const uint8_t command = (system & 0xF0) | (subCmd & 0x0F);
    const uint8_t idBytes[] = {
        static_cast<uint8_t>(commandId >> 8),
        static_cast<uint8_t>(commandId & 0xFF)
    };
    const uint16_t crc = calculateCrc16(command, idBytes, sizeof(idBytes));
    const uint8_t payload[] = {
        idBytes[0], idBytes[1],
        static_cast<uint8_t>(crc >> 8),
        static_cast<uint8_t>(crc & 0xFF)
    };

    {
        std::lock_guard<std::mutex> ackLock(ackMutex_);
        pendingCommandId_ = commandId;
        pendingAckReceived_ = false;
        pendingAckAccepted_ = false;
    }

    bool writeSucceeded = false;
    {
        std::lock_guard<std::mutex> writeLock(writeMutex_);
        writeSucceeded =
            writePacketUnlocked(system, subCmd, payload, sizeof(payload));
    }
    if (!writeSucceeded) {
        commandLock.unlock();
        RuntimeLog::error(
            "uart",
            "Control command write failed id=" + std::to_string(commandId));
        return CommandResult::WriteFailed;
    }

    std::unique_lock<std::mutex> ackLock(ackMutex_);
    const bool received = ackCondition_.wait_for(
        ackLock, timeout, [this] { return pendingAckReceived_; });
    const CommandResult result = !received
        ? CommandResult::Unconfirmed
        : (pendingAckAccepted_
            ? CommandResult::Acknowledged
            : CommandResult::Rejected);
    ackLock.unlock();
    commandLock.unlock();
    const auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - started).count();
    const std::string message =
        "Control command id=" + std::to_string(commandId) +
        " system=" + std::to_string(system) +
        " subcmd=" + std::to_string(subCmd) +
        " result=" +
        (result == CommandResult::Acknowledged ? "acknowledged" :
         result == CommandResult::Rejected ? "rejected" : "unconfirmed") +
        " duration_ms=" + std::to_string(duration);
    if (result == CommandResult::Acknowledged)
    {
        RuntimeLog::info("uart", message);
    }
    else
    {
        RuntimeLog::warning("uart", message);
    }
    return result;
}

// Modtager og behandler en pakke fra ATmega
bool IF_raspberry::receiveDataPi(Packet &out) {
    uint8_t byte = 0;
    while (readPhysicalByte(byte)) {
        const auto now = std::chrono::steady_clock::now();
        if (receiveState_ != ReceiveState::WaitingForStart &&
            now - lastReceiveByte_ > std::chrono::milliseconds(50)) {
            resetReceiveState();
        }
        lastReceiveByte_ = now;

        switch (receiveState_) {
        case ReceiveState::WaitingForStart:
            if (byte == START_BYTE) {
                receiveState_ = ReceiveState::Command;
            }
            break;
        case ReceiveState::Command:
            receiveCommand_ = byte;
            receiveState_ = ReceiveState::Length;
            break;
        case ReceiveState::Length:
            if (byte > MAX_DATA_LENGTH) {
                RuntimeLog::warning(
                    "uart",
                    "Discarding packet with invalid payload length=" +
                        std::to_string(byte));
                resetReceiveState();
                if (byte == START_BYTE) {
                    receiveState_ = ReceiveState::Command;
                }
                break;
            }
            receiveLength_ = byte;
            receiveIndex_ = 0;
            receiveState_ = receiveLength_ == 0
                ? ReceiveState::Checksum
                : ReceiveState::Payload;
            break;
        case ReceiveState::Payload:
            receivePayload_[receiveIndex_++] = byte;
            if (receiveIndex_ == receiveLength_) {
                receiveState_ = ReceiveState::Checksum;
            }
            break;
        case ReceiveState::Checksum:
            if (byte == calculateChecksum(
                    receiveCommand_, receiveLength_, receivePayload_.data())) {
                out.system = receiveCommand_ & 0xF0;
                out.subCmd = receiveCommand_ & 0x0F;
                out.len = receiveLength_;
                for (uint8_t i = 0; i < receiveLength_; ++i) {
                    out.data[i] = receivePayload_[i];
                }
                resetReceiveState();
                return true;
            }
            std::cerr << "UART checksum error" << std::endl;
            RuntimeLog::warning("uart", "UART checksum error");
            resetReceiveState();
            if (byte == START_BYTE) {
                receiveState_ = ReceiveState::Command;
            }
            break;
        }
    }
    return false;
}

void IF_raspberry::resetReceiveState() {
    receiveState_ = ReceiveState::WaitingForStart;
    receiveLength_ = 0;
    receiveIndex_ = 0;
}

void IF_raspberry::handlePacket(const Packet &p) {
    RuntimeLog::info(
        "uart",
        "RX packet system=" + std::to_string(p.system) +
            " subcmd=" + std::to_string(p.subCmd) +
            " length=" + std::to_string(p.len));

    switch (p.system) {
        case SYS_SENSOR:
            if (p.subCmd == SUB_DATA) {
                if (p.len < 3) {
                    std::cerr << "Sensor data packet is too short" << std::endl;
                    RuntimeLog::warning("uart", "Ignored short sensor data packet");
                    break;
                }

                const uint16_t cm =
                    (static_cast<uint16_t>(p.data[0]) << 8) | p.data[1];

                const int ir = p.data[2];

                const std::string rfid = rfidToString(&p.data[3], p.len - 3);

                if (!rfid.empty()) {
                    routeQueue_.setQueueTerminal("RFID: " + rfid);
                }
                const auto queueUpdateStarted = std::chrono::steady_clock::now();
                const bool replaced = routeQueue_.setQueueData(rfid, ir, cm);
                const auto queueUpdateDuration =
                    std::chrono::steady_clock::now() - queueUpdateStarted;
                if (queueUpdateDuration > std::chrono::milliseconds(250))
                {
                    RuntimeLog::warning(
                        "queue",
                        "setQueueData blocked duration_ms=" +
                            std::to_string(
                                std::chrono::duration_cast<std::chrono::milliseconds>(
                                    queueUpdateDuration).count()));
                }
                if (replaced)
                {
                    RuntimeLog::warning(
                        "queue",
                        "A pending sensor snapshot was replaced by a newer one");
                }
            }

            else if (p.subCmd == SUB_JUNCTION) {
                if (p.len < 1) {
                    std::cerr << "Junction packet is missing its status byte" << std::endl;
                    RuntimeLog::warning("uart", "Ignored junction packet without status");

                    break;
                }
                routeQueue_.setQueueTerminal(
                    p.data[0] != 0 ? "Junction detected" : "Junction not detected");
            }
            break;
            case SYS_STATE:
                if (p.subCmd == SUB_JUNCTION_REQUEST) {
                    if (p.len != 1) {
                        std::cerr << "Junction request must contain a request ID" << std::endl;
                        RuntimeLog::warning("route", "Ignored junction request with invalid length");
                        break;
                    }

                    const uint8_t requestId = p.data[0];
                    const JunctionAction action =
                        routeQueue_.junctionActionForRequest(requestId);
                    RuntimeLog::info(
                        "route",
                        "Junction request id=" + std::to_string(requestId) +
                            " action=" +
                            (action == JunctionAction::PickUp ? "pickup" :
                             action == JunctionAction::PassThrough ? "pass" : "finished"));
                    if (action == JunctionAction::RouteFinished) {
                        routeQueue_.setQueueTerminal(
                            "Route finished; waiting for a new route");
                        const uint16_t responseCrc = calculateCrc16(
                            static_cast<uint8_t>(SYS_STATE | SUB_ROUTE_FINISHED),
                            &requestId, 1);
                        const uint8_t response[] = {
                            requestId,
                            static_cast<uint8_t>(responseCrc >> 8),
                            static_cast<uint8_t>(responseCrc & 0xFF)
                        };
                        sendDataPi(
                            SYS_STATE, SUB_ROUTE_FINISHED,
                            response, sizeof(response));
                    }
                    else {
                        const uint8_t response[] = {
                            requestId,
                            static_cast<uint8_t>(action == JunctionAction::PickUp)
                        };
                        const uint16_t responseCrc = calculateCrc16(
                            static_cast<uint8_t>(SYS_STATE | SUB_JUNCTION_RESPONSE),
                            response, sizeof(response));
                        const uint8_t responseWithCrc[] = {
                            response[0], response[1],
                            static_cast<uint8_t>(responseCrc >> 8),
                            static_cast<uint8_t>(responseCrc & 0xFF)
                        };
                        const int junction = routeQueue_.getJunction();
                        routeQueue_.setQueueTerminal(
                            std::string("Pickup at junction: ") +
                            (response[1] != 0 ? "yes" : "no")
                            + " (" + std::to_string(junction) + ")");
                        sendDataPi(
                            SYS_STATE, SUB_JUNCTION_RESPONSE,
                            responseWithCrc, sizeof(responseWithCrc));
                    }
                }

                if (p.subCmd == SUB_PICKUP_REQUEST) {
                    const bool correlated = p.len == 11;
                    if (!correlated && p.len != MAX_RFID_UID_LENGTH) {
                        std::cerr << "RFID UID must contain 7 bytes" << std::endl;
                        RuntimeLog::warning("rfid", "Ignored pickup request with invalid UID length");
                        const uint8_t response = 0;
                        sendDataPi(SYS_STATE, SUB_RFID_RESPONSE, &response, 1);
                        break;
                    }

                    uint16_t requestId = 0;
                    const uint8_t* uid = p.data;
                    if (correlated) {
                        requestId =
                            (static_cast<uint16_t>(p.data[0]) << 8) | p.data[1];
                        uid = &p.data[2];
                        const uint16_t expectedCrc = calculateCrc16(
                            static_cast<uint8_t>(SYS_STATE | SUB_PICKUP_REQUEST), p.data, 9);
                        const uint16_t receivedCrc =
                            (static_cast<uint16_t>(p.data[9]) << 8) | p.data[10];
                        if (expectedCrc != receivedCrc) {
                            std::cerr << "RFID request CRC error" << std::endl;
                            RuntimeLog::warning("rfid", "Pickup request CRC mismatch");
                            const uint8_t response[] = {
                                static_cast<uint8_t>(requestId >> 8),
                                static_cast<uint8_t>(requestId & 0xFF),
                                0
                            };
                            const uint16_t responseCrc = calculateCrc16(
                                static_cast<uint8_t>(SYS_STATE | SUB_RFID_RESPONSE),
                                response, sizeof(response));
                            const uint8_t responseWithCrc[] = {
                                response[0], response[1], response[2],
                                static_cast<uint8_t>(responseCrc >> 8),
                                static_cast<uint8_t>(responseCrc & 0xFF)
                            };
                            sendDataPi(
                                SYS_STATE, SUB_RFID_RESPONSE,
                                responseWithCrc, sizeof(responseWithCrc));
                            break;
                        }
                    }

                    const std::string rfid = rfidToString(uid, MAX_RFID_UID_LENGTH);
                    const int junction = routeQueue_.getJunction();
                    const bool accepted =
                        junction > 0 && rfidSystem_.validateRFID(rfid, junction);

                    //std::cout << "RFID: " << rfid << std::endl;
                    routeQueue_.setQueueTerminal(
                        std::string("RFID: ") + rfid + (accepted ? " accepted" : " rejected"));
                    if (correlated) {
                        const uint8_t response[] = {
                            static_cast<uint8_t>(requestId >> 8),
                            static_cast<uint8_t>(requestId & 0xFF),
                            static_cast<uint8_t>(accepted)
                        };
                        const uint16_t responseCrc = calculateCrc16(
                            static_cast<uint8_t>(SYS_STATE | SUB_RFID_RESPONSE),
                            response, sizeof(response));
                        const uint8_t responseWithCrc[] = {
                            response[0], response[1], response[2],
                            static_cast<uint8_t>(responseCrc >> 8),
                            static_cast<uint8_t>(responseCrc & 0xFF)
                        };
                        sendDataPi(
                            SYS_STATE, SUB_RFID_RESPONSE,
                            responseWithCrc, sizeof(responseWithCrc));
                    } else {
                        const uint8_t response = accepted ? 1 : 0;
                        sendDataPi(SYS_STATE, SUB_RFID_RESPONSE, &response, 1);
                    }
                }
            break;

        case SYS_SYSTEM:
            if (p.subCmd == SUB_ACK && p.len == 5) {
                const uint16_t commandId =
                    (static_cast<uint16_t>(p.data[0]) << 8) | p.data[1];
                const uint8_t command = static_cast<uint8_t>(SYS_SYSTEM | SUB_ACK);
                const uint16_t expectedCrc = calculateCrc16(command, p.data, 3);
                const uint16_t receivedCrc =
                    (static_cast<uint16_t>(p.data[3]) << 8) | p.data[4];

                if (expectedCrc == receivedCrc) {
                    bool matchesPendingCommand = false;
                    {
                        std::lock_guard<std::mutex> lock(ackMutex_);
                        if (commandId == pendingCommandId_) {
                            pendingAckAccepted_ = p.data[2] != 0;
                            pendingAckReceived_ = true;
                            ackCondition_.notify_all();
                            matchesPendingCommand = true;
                        }
                    }
                    if (!matchesPendingCommand) {
                        RuntimeLog::warning(
                            "uart",
                            "Received ACK for unexpected command id=" +
                                std::to_string(commandId));
                    }
                }
                else {
                    RuntimeLog::warning(
                        "uart",
                        "Control ACK CRC mismatch id=" + std::to_string(commandId));
                }
            } else if (p.subCmd == SUB_STATUS && p.len >= 1) {
                // STATUS LOG

                //std::cout << "Status: " << (int)p.data[0] << std::endl;
                routeQueue_.setQueueTerminal("Status: " + std::to_string((int)p.data[0]));


            } else if (p.subCmd == SUB_LOG) {
            // System LOG

            std::string str(
                reinterpret_cast<const char*>(p.data),
                p.len
            );

            //std::cout << str;
            //std::cout.flush();

            routeQueue_.setQueueTerminal(str);
        }
            break;

        case SYS_ERROR:
            if (p.subCmd == SUB_LOST) {
                routeQueue_.setQueueTerminal("Lost rute. Manuel aktion required");
                RuntimeLog::warning("route", "ATmega reported route lost");
            } else {
                std::cerr << "ATmega rapporterer fejlkode " << (int)p.subCmd << std::endl;
                RuntimeLog::error(
                    "atmega",
                    "ATmega reported error code=" + std::to_string(p.subCmd));
            }
            break;

        default:
            //Ingen case opfyldt
            std::cerr << "Ukendt system-ID: " << (int)p.system << std::endl;
            RuntimeLog::warning(
                "uart",
                "Received unknown system ID=" + std::to_string(p.system));
            routeQueue_.setQueueTerminal("Uart fejl");
            break;
    }
}