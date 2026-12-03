#include "Backend.h"

#include <chrono>
#include <condition_variable>
#include <thread>

namespace
{
std::mutex httpMutex;
std::condition_variable httpCV;
bool available_data = false;
}


Backend::Backend(const int port, const std::string& address, D_queue& queue,IF_raspberry& atmega)
    : queue_(queue), atmega_(atmega)
{
    server_ = restinio::run_async<traits_t>(
        restinio::own_io_context(),
        restinio::server_settings_t<traits_t>{}
            .address(address)
            .port(port)
            .request_handler(createRouter()),
        1u);
        
}



//funktion tager en path til en file, og retunere indholdet som en string
std::string Backend::loadFile(const std::string& path)
{
    std::ifstream file(path);
    if(!file)
        return "<h1>Could not open dashboard.html</h1>";
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}


auto Backend::createCommandHandler(const std::string& actionName)
{
    return [actionName,this](auto req, auto)
    {
        std::cout << actionName << std::endl;
        std::cout << req->body() << std::endl;
        if (!this->readJson(req->body())) {
            auto response = req->create_response(restinio::status_bad_request());
            response.set_body("Invalid command or payload");
            return response.done();
        }

        auto response = req->create_response();
        response.set_body("OK");
        return response.done();
    };
}

bool Backend::readJson(const std::string& body)
{
    rapidjson::Document doc;
    doc.Parse(body.c_str());

    if (!doc.IsObject() || !doc.HasMember("command") || !doc["command"].IsString())
        return false;

    std::string command = doc["command"].GetString();
    if (command== "Manuel_on"){
        atmega_.sendDataPi(SYS_STATE, SUB_MANUEL_STATE, nullptr, 0);
        return true;
    }
    if (command == "Manuel_off"){
        atmega_.sendDataPi(SYS_STATE, SUB_AUTOMATIC_STATE, nullptr, 0);
        return true;
    }
    if (command == "stop") {
        atmega_.sendDataPi(SYS_MANUEL_DRIVE, SUB_stop, nullptr, 0);
        return true;
    }
    if (command == "forward_right") {
        atmega_.sendDataPi(SYS_MANUEL_DRIVE, SUB_forward_right, nullptr, 0);
        return true;
    }
    if (command == "forward_left") {
        atmega_.sendDataPi(SYS_MANUEL_DRIVE, SUB_forward_left, nullptr, 0);
        return true;
    }
    if (command == "backward_right") {
        atmega_.sendDataPi(SYS_MANUEL_DRIVE, SUB_backward_right, nullptr, 0);
        return true;
    }
    if (command == "backward_left") {
        atmega_.sendDataPi(SYS_MANUEL_DRIVE, SUB_backward_left, nullptr, 0);
        return true;
    }
    if (command == "forward") {
        atmega_.sendDataPi(SYS_MANUEL_DRIVE, SUB_forward, nullptr, 0);
        return true;
    }
    if (command == "backward") {
        atmega_.sendDataPi(SYS_MANUEL_DRIVE, SUB_backward, nullptr, 0);
        return true;
    }
    if (command == "sendRoute")
    {
        if (!doc.HasMember("houses") || !doc["houses"].IsArray() ||
            doc["houses"].Size() != D_Route::HOUSE_COUNT)
        {
            return false;
        }

        D_Route::PickupPlan houses{};
        for (rapidjson::SizeType i = 0; i < doc["houses"].Size(); ++i)
        {
            const auto& house = doc["houses"][i];
            if (!house.IsInt() || (house.GetInt() != 0 && house.GetInt() != 1))
            {
                return false;
            }
            houses[i] = house.GetInt() == 1;
        }

        queue_.setQueueRute(D_Route(houses));
        atmega_.sendDataPi(SYS_STATE, SUB_READY_TO_DRIVE, nullptr, 0);
        return true;
    }

    return false;
}


auto Backend::createPathHandler(const std::string& loadfilepath,const std::string& fileType)
{
    return [loadfilepath,fileType,this](auto req, auto)
        {
            if (loadfilepath == "../Software/web/manuel.html")
            atmega_.sendDataPi(SYS_STATE, SUB_MANUEL_SCREEN, nullptr, 0);        // Jannick funktion
            if (loadfilepath == "../Software/web/dashboard.html")
            atmega_.sendDataPi(SYS_STATE, SUB_AUTO_SCREEN, nullptr, 0);        // Jannick funktion
            if (loadfilepath == "../Software/web/terminal.html")
            atmega_.sendDataPi(SYS_STATE, SUB_TERMINAL_SCREEN, nullptr, 0); 
            auto response = req->create_response();
            response.append_header(restinio::http_field::content_type,fileType);
            response.set_body(loadFile(loadfilepath));
            return response.done();
        };
    }

auto Backend::createImageHandler(const std::string& loadfilepath)
{
    return [loadfilepath,this](auto req, auto)
        {
            std::ifstream file(loadfilepath,std::ios::binary);

            std::ostringstream buffer;
            buffer << file.rdbuf();

            auto response = req->create_response();
            response.append_header(restinio::http_field::content_type,"image/png");
            response.set_body(buffer.str());
            return response.done();
        };
    }


auto Backend::createSensorDataHandler()
{
    return [this](auto req, auto)
    {
        std::lock_guard<std::mutex> lock(dataMutex_);

        rapidjson::Document doc;
        doc.SetObject();

        auto& allocator = doc.GetAllocator();

        doc.AddMember("IRStatus", IRSTATUS_, allocator);
        doc.AddMember("rfid", rapidjson::Value(RFID_Variable_.c_str(), allocator), allocator);
        doc.AddMember("afstand", Afstand_Variable_, allocator);
        doc.AddMember("terminalLinje", rapidjson::Value(Linje_.c_str(), allocator), allocator);
        const auto route = queue_.getRouteProgress();
        doc.AddMember("houseindex_", route.junction, allocator);
        doc.AddMember("routeActive", route.active, allocator);
        doc.AddMember("routeComplete", route.complete, allocator);
        rapidjson::StringBuffer buffer;
        rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);

        doc.Accept(writer);

        auto response = req->create_response();

        response.append_header(
            restinio::http_field::content_type,
            "application/json"
        );

        response.set_body(buffer.GetString());

        return response.done();
    };
}


/*
Hver gang serveren modtager et request fra browseren bliver createRouter 
taget i brug. Request kommer fra når du åbner url eller browseren beder om 
information såsom css file eller billeder.
*/


std::unique_ptr<router_t> Backend::createRouter()
{
    auto router = std::make_unique<router_t>();
    
    /*
    Vi laver et objekt der kan håndtere request fra browseren. 
    denne kalder vi router.
    denne har den indbyggede metode http_get
    som tager to parameter i vores brug første parameter
    er hvilken respons browseren kalder, dette kan være en url eller information
    anden parameter er hvilken respons den skal levere, dette er en funktion. 
    fordi vi laver en funktion til et specifik scenarie vi ikke bruger senere,
    tager vi brug af lambda, dette er en måde at lave funktion direkte i en variable.
    */ 

    router->http_get("/", createPathHandler("../Software/web/dashboard.html","text/html; charset=utf-8"));

    router->http_get("/manuel/", createPathHandler("../Software/web/manuel.html","text/html; charset=utf-8"));

    router->http_get("/terminal/", createPathHandler("../Software/web/terminal.html","text/html; charset=utf-8"));

    router->http_get("/css/style.css", createPathHandler("../Software/web/css/style.css","text/css")); 

    router->http_get("/js/javascript.js", createPathHandler("../Software/web/js/javascript.js","application/javascript"));

    router->http_get("/img/House.png", createImageHandler("../Software/web/img/House.png"));

    router->http_get("/img/Icon.png", createImageHandler("../Software/web/img/Icon.png")); 

    // Nu kommer Json commands fra browseren
    
    router->http_post("/sendRoute", createCommandHandler("Send Command:"));

    router->http_post("/drive", createCommandHandler("Drive Command:"));

    router->http_get("/sensorData", createSensorDataHandler());

    router->http_get("/sendData", createSensorDataHandler());

    router->http_post("/Lukarm",
        [this](auto req, auto)
    {
        queue_.setQueueTerminal("Lukker armen");
        notifyDataAvailable();
        atmega_.sendDataPi(SYS_MANUEL_ARM, SUB_ARM_GRIB, nullptr, 0);
        auto response = req->create_response();
        response.set_body("OK");
        return response.done();
    }
);

    router->http_post("/Aabenarm",        
        [this](auto req, auto)
    {
        queue_.setQueueTerminal("Åbner armen");
        notifyDataAvailable();
        atmega_.sendDataPi(SYS_MANUEL_ARM, SUB_ARM_REALESE, nullptr, 0); 

        // Jannick funktion

        auto response = req->create_response();
        response.set_body("OK");
        return response.done();
    }
);

    router->http_post("/PositivRotation",         
        [this](auto req, auto)
    {
        queue_.setQueueTerminal("Rotere armen op");
        notifyDataAvailable();
        atmega_.sendDataPi(SYS_MANUEL_ARM, SUB_ARM_UP, nullptr, 0);

        // Jannick funktion

        auto response = req->create_response();
        response.set_body("OK");
        return response.done();
    }
);

    router->http_post("/NegativRotation", 
            
        [this](auto req, auto)
    {
        queue_.setQueueTerminal("Rotere armen ned");
        notifyDataAvailable();
        atmega_.sendDataPi(SYS_MANUEL_ARM, SUB_ARM_DOWN, nullptr, 0);

        // Jannick funktion

        auto response = req->create_response();
        response.set_body("OK");
        return response.done();
    }
);

    router->http_post("/ClearTerminal", 
            
        [this](auto req, auto)
    {
        
        // Jannick funktion

        auto response = req->create_response();
        response.set_body("OK");
        return response.done();
    }
);

 router->http_post("/rystcontainer",         
        [this](auto req, auto)
    {
        queue_.setQueueTerminal("🕺🕺🕺 shake it baby 🕺🕺🕺");
        notifyDataAvailable();
        atmega_.sendDataPi(SYS_MANUEL_ARM, SUB_ARM_SHAKE, nullptr, 0);

        // Jannick funktion

        auto response = req->create_response();
        response.set_body("OK");
        return response.done();
    }
 );

router->http_post("/manuelbtn", createCommandHandler("Manuel Button"));

     auto createHouseIndexHandler = [this](bool increment)
    {
        return [this, increment](auto req, auto)
        {
            const bool updated = increment
                ? queue_.incrementjunction()
                : queue_.decrementjunction();
            if (!updated)
            {
                auto response = req->create_response(restinio::status_conflict());
                response.set_body("No active route");
                return response.done();
            }

            auto response = req->create_response();
            response.set_body(std::to_string(queue_.getRouteProgress().junction));
            return response.done();
        };
    };

    router->http_post("/Houseindexplus", createHouseIndexHandler(true));
    router->http_post("/HouseindexMinus", createHouseIndexHandler(false));



    return router; 
}

void Backend::setData(const std::string RFID_Variable,int IRSTATUS,int Afstand_Variable){
    std::lock_guard<std::mutex> lock(dataMutex_);
    dataFlag_ = true;
    RFID_Variable_ = RFID_Variable;
    IRSTATUS_ = IRSTATUS;
    Afstand_Variable_ = Afstand_Variable;
}

void Backend::setTerminal(const std::string Linje){
    std::lock_guard<std::mutex> lock(dataMutex_);
    terminalFlag_ = true;
    Linje_ = Linje;
}

void Backend::notifyDataAvailable()
{
    {
        std::lock_guard<std::mutex> lock(httpMutex);
        available_data = true;
    }

    httpCV.notify_one();
}

void Backend::httpThread(Backend& backend, D_queue& queue)
{
   std::unique_lock<std::mutex> lock(httpMutex);
   while (true)
   {
      httpCV.wait(lock, [] { return available_data; });

      while (!queue.emptyQueuedata() || !queue.emptyQueueTerminal())
      {
          if (!queue.emptyQueuedata()) 
          {
            const auto data = queue.getQueueData();
            backend.setData(data.RFID, data.Ir, data.afstand);

         }
         else if (!queue.emptyQueueTerminal()) {
            const auto line = queue.getQueueTerminal();
            backend.setTerminal(line);
         }
         std::this_thread::sleep_for(std::chrono::seconds(2));
      }

      available_data = false;
   }
}
