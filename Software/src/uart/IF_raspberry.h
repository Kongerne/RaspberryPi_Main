#ifndef IF_RASPBERRY_H
#define IF_RASPBERRY_H

#include <iostream>
#include <stdint.h>
#include <array>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <vector>
#include <unistd.h> // Kræves for close() funktionen
#include <fcntl.h>     // open(), O_RDWR, O_NOCTTY
#include <termios.h>   // termios, cfmakeraw, B9600 osv.
#include <cstdio>      // perror()

#include "D_queue.h"
#include "D_RFID.h"

static const uint8_t START_BYTE = 0xAA;   // bruges i send og receive

// System-ID'er (øverste nibble i CMD-bytet). Skal være ens på ATmega og Pi.
// system-ID = hvilket delsystem beskeden handler om.
// ATmega -> Pi: 0x40 = sensordata, 0x50 = status, 0x60 = RFID, 0x00 = fejl
enum SystemId : uint8_t {
    SYS_ERROR           = 0x00,    
    SYS_STATE           = 0x10,
    SYS_SENSOR          = 0x20,
    SYS_SYSTEM          = 0x30,
    SYS_MANUEL_DRIVE    = 0x40,
    SYS_MANUEL_ARM      = 0x50,

};

//Dataopacket struct til at holde modtagne pakker. Indeholder system, subCmd, længde og data.
struct Packet {
    uint8_t system;
    uint8_t subCmd;
    uint8_t len;
    uint8_t data[16];
};

enum SubCmd : uint8_t {
    // SYS_SENSOR
    SUB_DATA              = 0x01,   // distance [0..1], IR [2], optional binary RFID UID [3..]
    SUB_JUNCTION          = 0x02,   // eksisterende: data[0] != 0 betyder i kryds
    SUB_UL_REQUEST        = 0x03,   // gammel: forespørgsel om ultralyd
    SUB_UL_RESPONSE       = 0x04,   // gammel: svar, data[0..1] = afstand i cm

    // SYS_RFID
    SUB_RFID_UID          = 0x01,   // eksisterende: data = chip-UID
    SUB_RFID_REQUEST      = 0x02,   // gammel: forespørgsel om RFID-chip

    // SYS_State
    SUB_PICKUP_REQUEST    = 0x01,   // legacy UID; extended: 16-bit request-ID, UID, CRC16
    SUB_JUNCTION_REQUEST  = 0x02,   // data[0] = request-ID
    SUB_RFID_RESPONSE     = 0x03,   // legacy decision; extended: 16-bit request-ID, decision, CRC16
    SUB_JUNCTION_RESPONSE = 0x06,   // data[0] = request-ID, data[1] = pickup-beslutning
    SUB_MANUEL_SCREEN     = 0x03,
    SUB_AUTO_SCREEN       = 0x04,
    SUB_TERMINAL_SCREEN   = 0X05,
    SUB_MANUEL_STATE      = 0X06,
    SUB_AUTOMATIC_STATE   = 0X07,
    SUB_READY_TO_DRIVE    = 0x08,   // Ny rute er klar
    SUB_ROUTE_FINISHED    = 0x09,   // data[0] = request-ID for afsluttende junction
    // SYS_ARM
    SUB_CLOSE_REQUEST       = 0x01,  // gammel: start afhentning
    SUB_OPEN_REQUEST        = 0x02,
    SUB_LIFT_REQUEST        = 0x03,
    SUB_LOWER_REQUEST       = 0x04,
    SUB_SHAKE_REQUEST       = 0x05,


    // SYS_MANUEL_drive
    SUB_stop                 = 0x01,  // gammel: start afhentning
    SUB_forward_right        = 0x02,
    SUB_forward_left         = 0x03,
    SUB_backward_right       = 0x04,
    SUB_backward_left        = 0x05,
    SUB_forward              = 0x06,  // gammel: start afhentning
    SUB_backward             = 0x07,

    //SYS_MANUEL_ARM
    SUB_ARM_UP           = 0x01,  
    SUB_ARM_DOWN         = 0x02,
    SUB_ARM_GRIB         = 0x03,
    SUB_ARM_REALESE      = 0x04,
    SUB_ARM_SHAKE        = 0x05,

    // SYS_SYSTEM
    SUB_STATUS            = 0x01,    // eksisterende: data[0] = CollectionStatus'
    SUB_LOG               = 0x02,
    SUB_LOST              = 0x03,
    SUB_ACK               = 0x04,   // command-ID, accepted flag, CRC16
};

enum ErrorCode : uint8_t {       // SYS_ERROR: subCmd er selve fejlkoden
    ERR_BAD_START  = 0x01,
    ERR_BAD_LENGTH = 0x02,
    ERR_CHECKSUM   = 0x03,
    ERR_UNKNOWN_ID = 0x04,
    ERR_TIMEOUT    = 0x05
};

enum class CollectionStatus : uint8_t {
    IDLE = 0x00, 
    IN_PROGRESS = 0x01, 
    DONE = 0x02, 
    FAILED = 0x03, 
    UNKNOWN = 0xFF
};

class IF_raspberry {
public:
    enum class CommandResult {
        Acknowledged,
        Rejected,
        Unconfirmed,
        WriteFailed,
        Invalid
    };

private:
    int uartFileDescriptor;   // Fil-descriptor til Raspberry Pi seriel port
    D_queue& routeQueue_;
    D_RFID& rfidSystem_;

    // Maksimal datalængde i en pakke. Skal være ens på ATmega og Pi.
    static const uint8_t MAX_DATA_LENGTH = 16;

    std::mutex writeMutex_;
    std::mutex commandMutex_;
    std::mutex ackMutex_;
    std::condition_variable ackCondition_;
    uint16_t nextCommandId_ = 0;
    uint16_t pendingCommandId_ = 0;
    bool pendingAckReceived_ = false;
    bool pendingAckAccepted_ = false;

    enum class ReceiveState {
        WaitingForStart,
        Command,
        Length,
        Payload,
        Checksum
    };

    ReceiveState receiveState_ = ReceiveState::WaitingForStart;
    uint8_t receiveCommand_ = 0;
    uint8_t receiveLength_ = 0;
    uint8_t receiveIndex_ = 0;
    std::array<uint8_t, MAX_DATA_LENGTH> receivePayload_{};
    std::chrono::steady_clock::time_point lastReceiveByte_{};

    bool writePacketUnlocked(uint8_t system, uint8_t subCmd,
                             const uint8_t* dataPayload, uint8_t len);
    bool writeBytesUnlocked(const uint8_t* bytes, size_t length);
    uint16_t calculateCrc16(uint8_t command, const uint8_t* data,
                            uint8_t length) const;
    void resetReceiveState();

    // Læser én byte fra UART'en. Returnerer sand hvis en byte blev læst.
    // Returnerer falsk ved timeout (se VTIME i openUart).
    bool readPhysicalByte(uint8_t &byte);
    // Til at beregne checksum som sum af alle bytes - Til sikkerhedstjek ved modtagelse.
    uint8_t calculateChecksum(uint8_t cmd, uint8_t len, const uint8_t* dataPayload);

public:
    // Åbner og sætter UART'en op i rå tilstand (9600 baud, 8N1).
    // Returnerer fil-descriptor, eller -1 ved fejl.
    // Baudraten skal matche Serial.begin(...) på ATmega.
    static int openUart(const char* device = "/dev/serial0");


    // Fælles funktion til at samle og sende data via UART på Raspberry Pi
    bool sendDataPi(uint8_t system, uint8_t subCmd, const uint8_t* dataPayload, uint8_t len);
    CommandResult sendCommandPi(uint8_t system, uint8_t subCmd,
                               std::chrono::milliseconds timeout = std::chrono::milliseconds(100));
    //Fællesfunktion til at modtage bytes
    bool receiveDataPi(Packet &out);   // true hvis en gyldig pakke blev modtaget
    //Til at håndtere modtagne pakker. Her er system-ID = hvilket delsystem beskeden handler om
    void handlePacket(const Packet &p);

    //Konstruktoer
    explicit IF_raspberry(int fd, D_queue& routeQueue, D_RFID& rfidSystem)
        : uartFileDescriptor(fd),
          routeQueue_(routeQueue),
          rfidSystem_(rfidSystem)
    {}

    //destruktor
    ~IF_raspberry() {
        if (uartFileDescriptor >= 0) {
            close(uartFileDescriptor);
        }
    }
};

#endif 