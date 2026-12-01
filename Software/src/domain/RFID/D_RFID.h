#pragma once

#include <string>



class Affaldsbeholder //Class for der holder styr på affaldsbeholdere
{
private:
    std::string chipUID;
    int ID_nr;

public:    
    Affaldsbeholder(std::string chipUID_, int ID_nr_);

    std::string getChipUID() const;
    int getID_nr() const;
};

struct D_RFID //Struct for D_RFID
{
public:
    D_RFID();

    bool validateRFID(const std::string& RFID_ID_, const int junction_);
    Affaldsbeholder beholdere[5];
};