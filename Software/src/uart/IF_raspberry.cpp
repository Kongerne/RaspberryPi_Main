#include "IF_raspberry.h"

namespace
{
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
        return -1;
    }

    termios tty{};
    if (tcgetattr(fd, &tty) != 0) {
        perror("tcgetattr");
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
        close(fd);
        return -1;
    }
    return fd;
}


void IF_raspberry::writePhysicalBytePi(uint8_t byte) {
    ssize_t bytesWritten = write(uartFileDescriptor, &byte, 1); //wrote forventer pointer

    if(bytesWritten != 1) {
        std::cerr << "UART write failed" << std::endl;
    }
}

//assigner argument som læste byte via reference
// Returnerer sand, hvis en byte blev læst. Falsk ved timeout.
bool IF_raspberry::readPhysicalByte(uint8_t &byte) {
    ssize_t bytesRead = read(uartFileDescriptor, &byte, 1);
    return bytesRead == 1;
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

// Fælles funktion til at samle og sende data via UART
// Pakkeformat: Startbyte, CMD, LEN, DATA, CHECKSUM
void IF_raspberry::sendDataPi(uint8_t system, uint8_t subCmd, const uint8_t* data, uint8_t len) {

    // Fejltjek
    if (data == nullptr && len > 0) {
        std::cerr << "Invalid data pointer" << std::endl;
        return;
    }
    if (subCmd > 0x0F) {
        std::cerr << "subCmd out of range" << std::endl;
        return;
    }
    if (len > MAX_DATA_LENGTH) {
        std::cerr << "Data too long" << std::endl;
        return;
    }

    uint8_t startByte = START_BYTE;   // Startbyte: signalerer at en ny pakke er på vej

    // Samler system-ID og subCmd i ét byte for at spare båndbredde.
    // system = øverste 4 bit, subCmd = nederste 4 bit.
    // Eksempel: system = 0x20 (0010 0000), subCmd = 0x03 (0000 0011) -> cmdField = 0x23
    uint8_t cmdField = (system & 0xF0) | (subCmd & 0x0F);

    // Udregning af checksum
    uint8_t checksumValue = calculateChecksum(cmdField, len, data);

    // Send pakken byte for byte
    writePhysicalBytePi(startByte);
    writePhysicalBytePi(cmdField);   // Indikerer system og handling
    writePhysicalBytePi(len);        // Antallet af databytes
    for (uint8_t i = 0; i < len; i++) {
        writePhysicalBytePi(data[i]);
    }
    writePhysicalBytePi(checksumValue);   // Fejltjek
}

// Modtager og behandler en pakke fra ATmega
bool IF_raspberry::receiveDataPi(Packet &out) {
    uint8_t startByte;
    uint8_t cmdField;
    uint8_t len;

    // Kasser bytes indtil startbyten (0xAA) findes. Det får os i takt igen
    // efter støj eller en afbrudt pakke. Ved timeout (ingen data) returnerer vi stille.
    do {
        if (!readPhysicalByte(startByte)) {
            //TIL TEST//
            //std::cout << "Ventede på startbyte (timeout)..." << std::endl;
            return false; // Timeout, ingen data modtaget
        }
        printf("[%02X] ", startByte); //TIL TEST
        fflush(stdout);
    } while (startByte != START_BYTE);

    // Læs CMD-felt (anden byte)
    if (!readPhysicalByte(cmdField)) {
        std::cerr << "Failed to read command field" << std::endl;
        return false; // Timeout, ingen data modtaget
    }

    // Læs længde (tredje byte)
    if (!readPhysicalByte(len)) {
        std::cerr << "Failed to read packet length" << std::endl;
        return false; // Timeout, ingen data modtaget
    }

    // Beskyt mod buffer overflow
    if (len > MAX_DATA_LENGTH) {
        std::cerr << "Invalid packet length!" << std::endl;
        return false; // Fejl, pakke for lang
    }

    uint8_t data[MAX_DATA_LENGTH];

    // Læs payload
    for (uint8_t i = 0; i < len; i++) {
        if (!readPhysicalByte(data[i])) {
            std::cerr << "Failed to read payload data" << std::endl;
            return false; // Timeout, ingen data modtaget
        }
    }

    uint8_t receivedChecksum;

    // Læs checksum
    if (!readPhysicalByte(receivedChecksum)) {
        std::cerr << "Failed to read checksum" << std::endl;
        return false; // Timeout, ingen data modtaget
    }

    // Beregn og valider checksum
    uint8_t calculatedChecksum = calculateChecksum(cmdField, len, data);
    if (receivedChecksum != calculatedChecksum) {
        std::cerr << "Checksum error!" << std::endl;
        return false; // Fejl, checksum mismatch
    }

    out.system = cmdField & 0xF0;
    out.subCmd = cmdField & 0x0F;
    out.len    = len;
    for (uint8_t i = 0; i < len; i++) {
        out.data[i] = data[i];
    }
    return true;
}

void IF_raspberry::handlePacket(const Packet &p) {
    switch (p.system) {
        case SYS_SENSOR:
            if (p.subCmd == SUB_DATA) {
                if (p.len < 3) {
                    std::cerr << "Sensor data packet is too short" << std::endl;
                    break;
                }

                const uint16_t cm =
                    (static_cast<uint16_t>(p.data[0]) << 8) | p.data[1];

                const int ir = p.data[2];

                const std::string rfid = rfidToString(&p.data[3], p.len - 3);

                std::cout << "UL: " << cm << " cm" << std::endl;
                if (!rfid.empty()) {
                    std::cout << "RFID: " << rfid << std::endl;
                    routeQueue_.setQueueTerminal("RFID: " + rfid);
                }
                routeQueue_.setQueueData(rfid, ir, cm);
            }

            else if (p.subCmd == SUB_JUNCTION) {
                if (p.len < 1) {
                    std::cerr << "Junction packet is missing its status byte" << std::endl;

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
                        break;
                    }

                    const uint8_t requestId = p.data[0];
                    const JunctionAction action =
                        routeQueue_.junctionActionForRequest(requestId);
                    if (action == JunctionAction::RouteFinished) {
                        routeQueue_.setQueueTerminal(
                            "Route finished; waiting for a new route");
                        sendDataPi(SYS_STATE, SUB_ROUTE_FINISHED, &requestId, 1);
                    }
                    else {
                        const uint8_t response[] = {
                            requestId,
                            static_cast<uint8_t>(action == JunctionAction::PickUp)
                        };
                        routeQueue_.setQueueTerminal(
                            std::string("Pickup at junction: ") +
                            (response[1] != 0 ? "yes" : "no"));
                        sendDataPi(SYS_STATE, SUB_JUNCTION_RESPONSE, response, sizeof(response));
                    }
                }

                if (p.subCmd == SUB_PICKUP_REQUEST) {
                    const std::string rfid = rfidToString(p.data, p.len);
                    if (p.len != 7) {
                        std::cerr << "RFID UID must contain 7 bytes" << std::endl;
                        const uint8_t response = 0;
                        sendDataPi(SYS_STATE, SUB_RFID_RESPONSE, &response, 1);
                        break;
                    }

                    const int junction = routeQueue_.getJunction();
                    const bool accepted =
                        junction > 0 && rfidSystem_.validateRFID(rfid, junction);
                    const uint8_t response = accepted ? 1 : 0;

                    std::cout << "RFID: " << rfid << std::endl;
                    routeQueue_.setQueueTerminal(
                        std::string("RFID: ") + rfid + (accepted ? " accepted" : " rejected"));
                    sendDataPi(SYS_STATE, SUB_RFID_RESPONSE, &response, 1);
                }
            break;

        case SYS_SYSTEM:
            if (p.subCmd == SUB_STATUS && p.len >= 1) {
                // STATUS LOG

                std::cout << "Status: " << (int)p.data[0] << std::endl;
                routeQueue_.setQueueTerminal("Status: " + std::to_string((int)p.data[0]));


            } else if (p.subCmd == SUB_LOG) {
            // System LOG

            std::string str(
                reinterpret_cast<const char*>(p.data),
                p.len
            );

            std::cout << str;
            std::cout.flush();

            routeQueue_.setQueueTerminal(str);
        }
            break;

        case SYS_ERROR:
            if (p.subCmd == SUB_LOST)
            {
                 routeQueue_.setQueueTerminal("Lost rute. Manuel aktion required");
            } else
            std::cerr << "ATmega rapporterer fejlkode " <<  (int)p.subCmd << std::endl;
            break;

        default:
            //Ingen case opfyldt
            std::cerr << "Ukendt system-ID: " << (int)p.system << std::endl;
            routeQueue_.setQueueTerminal("Uart fejl");
            break;
    }
}