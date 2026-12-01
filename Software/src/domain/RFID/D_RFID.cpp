#include "D_RFID.h"


Affaldsbeholder::Affaldsbeholder(std::string chipUID_, int ID_nr_)
    : chipUID(chipUID_), ID_nr(ID_nr_){}

std::string Affaldsbeholder::getChipUID() const{
    return(chipUID);
}

int Affaldsbeholder::getID_nr() const{
    return(ID_nr);
}

D_RFID::D_RFID()
    : beholdere{
    Affaldsbeholder("04A0F7AAA24080", 1),
    Affaldsbeholder("04D5F4AAA24080", 2),
    Affaldsbeholder("0436BCAAA24081", 3),
    Affaldsbeholder("0443F3AAA24081", 4),
    Affaldsbeholder("0400F7AAA24081", 5)
    } {}

bool D_RFID::validateRFID(const std::string& RFID_ID, const int junction)
{
    for(Affaldsbeholder& beholder : beholdere){
        if (beholder.getChipUID() == RFID_ID && beholder.getID_nr() == junction){
            return true;
        }
    }
    return false;
}

