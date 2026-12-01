#pragma once

#include "../Rute/D_rute.h"

#include <string>
#include <queue>

struct sensordata
{
    int afstand;
    int Ir;
    std::string RFID;
    int houseIndex;
};

class D_queue
{
private:
    std::queue<std::string> terminalQueue_;
    std::queue<sensordata> dataQueue_;
    std::queue<D_Route> ruteQueue_;

public:

    void setQueueTerminal(const std::string& terminalLinje)
    {
        terminalQueue_.push(terminalLinje);
    }

    void setQueueData(const std::string& RFID, int Ir, int afstand, int houseIndex)
    {
        dataQueue_.push({afstand, Ir, RFID, houseIndex});
    }

    void setQueueRute(const D_Route& rute)
    {
        ruteQueue_.push(rute);
    }

    std::string getQueueTerminal()
    {
        auto obj = terminalQueue_.front();
        terminalQueue_.pop();
        return obj;
    }

    sensordata getQueueData()
    {
        auto obj = dataQueue_.front();
        dataQueue_.pop();
        return obj;
    }

    D_Route getQueueRute()
    {
        auto obj = ruteQueue_.front();
        ruteQueue_.pop();
        return obj;
    }


    bool emptyQueueTerminal()
    {
        return terminalQueue_.empty();
    }

    bool emptyQueuedata()
    {
        return dataQueue_.empty();
    }    
    
    bool emptyQueueRute()
    {
        return ruteQueue_.empty();
    }
};
