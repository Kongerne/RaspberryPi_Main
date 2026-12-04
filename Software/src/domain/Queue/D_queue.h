#pragma once

#include "../Rute/D_rute.h"

#include <cstdint>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <utility>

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
    bool complete;
};

class D_queue
{
private:
    std::queue<std::string> terminalQueue_;
    std::optional<sensordata> dataQueue_;
    std::queue<D_Route> ruteQueue_;
    std::mutex queueMutex_;
    bool hasLastJunctionRequest_ = false;
    std::uint8_t lastJunctionRequestId_ = 0;
    JunctionAction lastJunctionAction_ = JunctionAction::RouteFinished;

public:

    void setQueueTerminal(const std::string& terminalLinje)
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        terminalQueue_.push(terminalLinje);
    }

    bool setQueueData(const std::string& RFID, int Ir, int afstand)
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        const bool replaced = dataQueue_.has_value();
        dataQueue_ = sensordata{afstand, Ir, RFID};
        return replaced;
    }

    void setQueueRute(const D_Route& rute)
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        while (!ruteQueue_.empty())
        {
            ruteQueue_.pop();
        }
        ruteQueue_.push(rute);
        hasLastJunctionRequest_ = false;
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
        auto obj = std::move(*dataQueue_);
        dataQueue_.reset();
        return obj;
    }

    JunctionAction junctionActionForRequest(std::uint8_t requestId)
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        // A retransmission must reuse its answer without advancing the route again.
        if (hasLastJunctionRequest_ && requestId == lastJunctionRequestId_)
        {
            return lastJunctionAction_;
        }

        if (ruteQueue_.empty())
        {
            lastJunctionAction_ = JunctionAction::RouteFinished;
        }
        else
        {
            lastJunctionAction_ = ruteQueue_.front().visitNextJunction();
        }

        lastJunctionRequestId_ = requestId;
        hasLastJunctionRequest_ = true;
        return lastJunctionAction_;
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
            return {false, -1, false};
        }

        const auto& route = ruteQueue_.front();
        const bool complete = route.isComplete();
        return {!complete, route.getJunction(), complete};
    }


    bool emptyQueueTerminal()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        return terminalQueue_.empty();
    }

    bool emptyQueuedata()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        return !dataQueue_.has_value();
    }    
    
    bool emptyQueueRute()
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        return ruteQueue_.empty();
    }
};
