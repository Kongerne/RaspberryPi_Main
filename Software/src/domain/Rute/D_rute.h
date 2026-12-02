#ifndef D_RUTE
#define D_RUTE

#include <cstddef>
#include <vector>

class D_Route
{
private:
    std::vector<bool> pickUpLocations_;
    std::size_t junctionCount_ = 0;

public:
    explicit D_Route(std::vector<bool> pickUpLocations);
    int getJunction() const;
    void Pushdecrementjunction();
    void Pushincrementjunction();
    int visitNextJunction();
    bool isComplete() const;
};
#endif 