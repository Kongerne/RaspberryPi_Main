#ifndef D_RUTE
#define D_RUTE

#include <cstddef>
#include <array>
#include <cstdint>

enum class JunctionAction : std::uint8_t
{
    PassThrough,
    PickUp,
    RouteFinished
};

class D_Route
{
public:
    static constexpr std::size_t HOUSE_COUNT = 5;
    static constexpr std::size_t TOTAL_JUNCTIONS = HOUSE_COUNT + 1;
    using PickupPlan = std::array<bool, HOUSE_COUNT>;

private:
    PickupPlan pickUpLocations_;
    std::size_t junctionCount_ = 0;

public:
    explicit D_Route(PickupPlan pickUpLocations);
    int getJunction() const;
    void Pushdecrementjunction();
    void Pushincrementjunction();
    JunctionAction visitNextJunction();
    bool isComplete() const;
};
#endif 