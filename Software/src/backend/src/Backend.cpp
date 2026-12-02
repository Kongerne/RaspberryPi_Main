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
        rapidjson::Document routeData;
        routeData.Parse(req->body().c_str());
        auto response = req->create_response();
        this->readJson(req->body());
        response.set_body("OK");
        return response.done();
    };
}

void Backend::readJson(const std::string& body)
{
    rapidjson::Document doc;
    doc.Parse(body.c_str());

    if (!doc.IsObject())
        return;

    if (!doc.HasMember("command"))
        return;

    if (!doc["command"].IsString())
        return;

    std::string command = doc["command"].GetString();

    if (command == "stop") {}
    if (command == "forward_right") {}
    if (command == "forward_left") {}
    if (command == "backward_right") {}
    if (command == "backward_left") {}
    if (command == "forward") {}
    if (command == "backward") {}
    if (command == "left") {}
    if (command == "right") {}
    if (command == "sendRoute")
    {
        if (doc.HasMember("houses") && doc["houses"].IsArray())
        {
            std::vector<bool> housesvec;

            for (const auto& house : doc["houses"].GetArray())
            {
                if (house.GetInt() == 1) 
                {
                    housesvec.push_back(true);
                }
                else 
                {
                    housesvec.push_back(false);
                }
            }
            queue_.setQueueRute(D_Route(housesvec));
        }
    }
}


auto Backend::createPathHandler(const std::string& loadfilepath,const std::string& fileType)
{
    return [loadfilepath,fileType,this](auto req, auto)
        {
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
        atmega_.sendDataPi(SYS_ARM, SUB_CLOSE_REQUEST, nullptr, 0);        // Jannick funktion

        auto response = req->create_response();
        response.set_body("OK");
        return response.done();
    }
);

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



    router->http_post("/Aabenarm",        
        [this](auto req, auto)
    {
        queue_.setQueueTerminal("Åbner armen");
        notifyDataAvailable();
        atmega_.sendDataPi(SYS_ARM, SUB_OPEN_REQUEST, nullptr, 0);        // Jannick funktion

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
        atmega_.sendDataPi(SYS_ARM, SUB_LIFT_REQUEST, nullptr, 0);        // Jannick funktion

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
        atmega_.sendDataPi(SYS_ARM, SUB_LOWER_REQUEST, nullptr, 0);        // Jannick funktion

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
        atmega_.sendDataPi(SYS_ARM, SUB_SHAKE_REQUEST, nullptr, 0);        // Jannick funktion

        // Jannick funktion

        auto response = req->create_response();
        response.set_body("OK");
        return response.done();
    }
 );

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
