#pragma once
// ---------------------------------------------------------------------------
// Class diagram: <<external>> NavigationService
// The real navigation system is external; this adapter simulates it by
// computing distance and compass direction from a campus landmark to the
// zone's coordinates.
// ---------------------------------------------------------------------------
#include <string>
#include <vector>

class ParkingZone;

class NavigationService {
public:
    explicit NavigationService(std::string serviceName);
    ~NavigationService();

    std::string getRoute(const std::string& userLocation, const ParkingZone& zone) const;

    const std::string& getServiceName() const { return serviceName_; }
    // Known campus starting points (name + coordinates) the user can choose from.
    struct Landmark {
        std::string name;
        double latitude;
        double longitude;
    };
    static std::vector<Landmark> landmarks();

private:
    std::string serviceName_;
};
