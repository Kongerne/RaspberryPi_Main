#include "D_rute.h"

D_Route::D_Route(PickupPlan pickUpLocations)
    : pickUpLocations_(pickUpLocations)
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

JunctionAction D_Route::visitNextJunction()
{
    if (isComplete())
    {
        return JunctionAction::RouteFinished;
    }

    if (junctionCount_ == HOUSE_COUNT)
    {
        ++junctionCount_;
        return JunctionAction::RouteFinished;
    }

    const bool pickUp = pickUpLocations_[junctionCount_];
    ++junctionCount_;

    return pickUp ? JunctionAction::PickUp : JunctionAction::PassThrough;
}

bool D_Route::isComplete() const
{
    return junctionCount_ >= TOTAL_JUNCTIONS;
}

