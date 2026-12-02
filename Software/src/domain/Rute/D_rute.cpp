#include "D_rute.h"

#include <utility>

D_Route::D_Route(std::vector<bool> pickUpLocations)
    : pickUpLocations_(std::move(pickUpLocations))
{

}

void D_Route::Pushdecrementjunction()
{
    if(junctionCount_!=0)
    {
    --junctionCount_;

    }
}

void D_Route::Pushincrementjunction()
{
    if (!isComplete())
    {
        ++junctionCount_;
    }
}


int D_Route::getJunction() const
{
    return static_cast<int>(junctionCount_);
}

int D_Route::visitNextJunction()
{
    if (isComplete())
    {
        return -1;
    }

    const int pickUp = pickUpLocations_[junctionCount_] ? 1 : 0;
    ++junctionCount_;

    return pickUp;
}

bool D_Route::isComplete() const
{
    return junctionCount_ >= pickUpLocations_.size();
}

