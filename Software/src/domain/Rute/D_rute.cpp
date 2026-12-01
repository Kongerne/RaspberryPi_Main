#include "../Lib/D_rute.h"

D_Route::D_Route(std::vector<bool> pickUpLocations)
    : pickUpLocations_(pickUpLocations),
      junctionCount_(0)
{

}

void D_Route::incrementJunctionCount()
{
    junctionCount_++;
}

int D_Route::getCurrentJunction()
{
    return junctionCount_;
}

bool D_Route::checkPickUpAtJunction()
{
    if (junctionCount_ < pickUpLocations_.size())
    {
        return pickUpLocations_[junctionCount_];
    }
    return false;
}

