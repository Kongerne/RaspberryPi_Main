#include <fstream>
#include <iostream>
#include <sstream>

#include <restinio/all.hpp>
#include <restinio/router/express.hpp>

#include <string>
#include <memory>
#include <condition_variable>

#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#include <Backend.h>
#include <iostream>
#include <thread>
#include <chrono>
#include <queue>
#include <mutex>

#include "../../domain/Queue/D_queue.h"


int main()
{   
   D_queue queue;
   constexpr int house_Index = 2;
   
   queue.setQueueTerminal("Volvo");
   queue.setQueueTerminal("BMW");
   queue.setQueueTerminal("Ford");
   queue.setQueueTerminal("Personen er i vejen");

   struct sensordata a1;
   
   a1.Ir = 0b101;
   a1.afstand = 69;
   a1.RFID ="bums";

   struct sensordata a2;
   
   a2.Ir = 0b011;
   a2.afstand = 49;
   a2.RFID ="du er en";

   struct sensordata a3;
   
   a3.Ir = 0b000;
   a3.afstand = 30;
   a3.RFID ="b";

   struct sensordata a4;
   
   a4.Ir = 0b101;
   a4.afstand = 50;
   a4.RFID =" ";


   queue.setQueueData(a1.RFID, a1.Ir, a1.afstand,house_Index);
   queue.setQueueData(a2.RFID, a2.Ir, a2.afstand,house_Index);
   queue.setQueueData(a3.RFID, a3.Ir, a3.afstand,house_Index);
   queue.setQueueData(a4.RFID, a4.Ir, a4.afstand,house_Index);

   Backend backend(8080, "0.0.0.0", queue);

   std::thread ht(&Backend::httpThread, std::ref(backend), std::ref(queue));
   backend.notifyDataAvailable();

   ht.join();
}