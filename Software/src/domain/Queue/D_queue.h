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
};

struct routeprogress
{
    bool active;
    int junction;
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

    void setQueueData(const std::string& RFID, int Ir, int afstand)
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        dataQueue_.push({afstand, Ir, RFID});
    }

    void setQueueRute(const D_Route& rute)
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        while (!ruteQueue_.empty())
        {
            ruteQueue_.pop();
        }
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

    bool incrementjunction()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        if (ruteQueue_.empty() || ruteQueue_.front().isComplete())
        {
            return false;
        }
        ruteQueue_.front().Pushincrementjunction();
        return true;
    }

    bool decrementjunction()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        if (ruteQueue_.empty() || ruteQueue_.front().isComplete())
        {
            return false;
        }
        ruteQueue_.front().Pushdecrementjunction();
        return true;
    }
    

    int getJunction()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        if (ruteQueue_.empty() || ruteQueue_.front().isComplete())
        {
            return -1;
        }
        return ruteQueue_.front().getJunction();
    }

    routeprogress getRouteProgress()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        if (ruteQueue_.empty())
        {
            return {false, -1};
        }

        const auto& route = ruteQueue_.front();
        return {!route.isComplete(), route.getJunction()};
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
