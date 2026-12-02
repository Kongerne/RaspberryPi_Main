
#pragma once

#include <string>
#include <memory>
#include <functional>
#include <mutex>
#include <array>
#include <queue>
#include <mutex>

#include <restinio/all.hpp>
#include <restinio/router/express.hpp>
#include "../../domain/Queue/D_queue.h"
#include "../uart/IF_raspberry.h"
#include <fstream>
#include <iostream>
#include <sstream>

#include <restinio/all.hpp>
#include <restinio/router/express.hpp>

#include <string>
#include <memory>

#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include "../../domain/Rute/D_rute.h"

namespace rr = restinio::router;
using router_t = rr::express_router_t<>;

class Backend
{
private:
    using traits_t = restinio::traits_t<
        restinio::asio_timer_manager_t,
        restinio::single_threaded_ostream_logger_t,
        router_t>;

    bool terminalFlag_ = false;
    bool dataFlag_ = false;
    int IRSTATUS_ = 0b0;
    int Afstand_Variable_ = 0;
    int houseindex_ = 0;
    std::string Linje_ = "Terminal Klar";
    std::string RFID_Variable_ = "";
    std::mutex dataMutex_;
    D_queue& queue_;
    IF_raspberry& atmega_;


    // Opretter router
    std::unique_ptr<router_t> createRouter();

    // Indlæser filer
    std::string loadFile(const std::string& path);

    // Opretter request handlers
    auto createCommandHandler(const std::string& actionName);

    auto createPathHandler(const std::string& loadfilepath,const std::string& fileType);

    auto createImageHandler(const std::string& loadfilepath);

    auto createSensorDataHandler();

    void readJson(const std::string& body);

    restinio::running_server_handle_t<traits_t> server_;

public:

    // Constructor
    Backend(const int port, const std::string& address, D_queue& queue,IF_raspberry& atmega);

    // Destructor
    ~Backend() = default;

    void setData(const std::string,int IRSTATUS,int Afstand_Variable,int houseindex);
    void setTerminal(const std::string);
    void notifyDataAvailable();
    static void httpThread(Backend& backend, D_queue& queue);
    
};
