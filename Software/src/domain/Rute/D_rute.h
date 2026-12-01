#ifndef D_RUTE
#define D_RUTE

#include <stdint.h>
#include <vector>

class D_Route
{
private:
    std::vector<bool> pickUpLocations_;
    int junctionCount_;

public:
    D_Route(std::vector<bool> pickUpLocations);

    void incrementJunctionCount();
    int getCurrentJunction();
    bool checkPickUpAtJunction();
};
#endif 