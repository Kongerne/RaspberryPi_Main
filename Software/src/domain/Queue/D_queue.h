#pragma once

#include "../Rute/D_rute.h"

#include <queue>
#include <mutex>
#include <string>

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
    std::mutex queueMutex_;

public:

    void setQueueTerminal(const std::string& terminalLinje)
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        terminalQueue_.push(terminalLinje);
    }

    void setQueueData(const std::string& RFID, int Ir, int afstand, int houseIndex)
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        dataQueue_.push({afstand, Ir, RFID, houseIndex});
    }

    void setQueueRute(const D_Route& rute)
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        ruteQueue_.push(rute);
    }

    std::string getQueueTerminal()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        if (!terminalQueue_.empty()){
            auto obj = terminalQueue_.front();
            terminalQueue_.pop();
            return obj;            
        }
        return "";
    }

    sensordata getQueueData()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        auto obj = dataQueue_.front();
        dataQueue_.pop();
        return obj;
    }

    int nextPickupAtJunction()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        while (!ruteQueue_.empty() && ruteQueue_.front().isComplete())
        {
            ruteQueue_.pop();
        }
        if (ruteQueue_.empty())
        {
            return -1;
        }

        return ruteQueue_.front().visitNextJunction();
    }

    void incrementjunction()
    {
        ruteQueue_.front().Pushincrementjunction();
    }

    void decrementjunction()
    {
        ruteQueue_.front().Pushdecrementjunction();
    }
    

    int getJunction()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        if (ruteQueue_.empty())
        {
            return -1;
        }
        return ruteQueue_.front().getJunction();
    }


    bool emptyQueueTerminal()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        return terminalQueue_.empty();
    }

    bool emptyQueuedata()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        return dataQueue_.empty();
    }    
    
    bool emptyQueueRute()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        return ruteQueue_.empty();
    }
};
