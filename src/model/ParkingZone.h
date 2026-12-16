#pragma once
// ---------------------------------------------------------------------------
// Class diagram: ParkingZone
//   ParkingZone <>-- (composition)  ParkingSpace
//   ParkingZone <>-- (aggregation)  GateBarrier
// Availability rule: available = capacity - occupied - reserved spaces.
// ---------------------------------------------------------------------------
#include <memory>
#include <string>
#include <vector>

class User;
class ParkingSpace;
class GateBarrier;

class ParkingZone : public std::enable_shared_from_this<ParkingZone> {
public:
    ParkingZone(std::string zoneId, std::string name, int capacity);
    ~ParkingZone();

    int getAvailableSpaces() const;
    int getOccupiedSpaces() const;
    void updateOccupancy(int delta);
    bool updateCapacity(int newCapacity);
    void setAccessRules(const std::vector<std::string>& categories);
    bool isAccessibleBy(const User& user) const;

    // --- encapsulated attribute access --------------------------------------
    const std::string& getZoneId() const { return zoneId_; }
    const std::string& getName() const { return name_; }
    void setName(const std::string& name) { name_ = name; }
    int getCapacity() const { return capacity_; }
    const std::vector<std::string>& getAllowedCategories() const { return allowedCategories_; }
    bool allowsCategory(const std::string& category) const;
    bool isReservationEnabled() const { return reservationEnabled_; }
    void setReservationEnabled(bool enabled) { reservationEnabled_ = enabled; }
    double getLatitude() const { return latitude_; }
    double getLongitude() const { return longitude_; }
    void setLocation(double latitude, double longitude);

    int getReservedSpaces() const;
    // UC-04 step 4 status indicator: "Available", "Nearly Full" or "Full".
    std::string getStatusLabel() const;

    // composition / aggregation
    const std::vector<std::shared_ptr<ParkingSpace>>& getSpaces() const { return spaces_; }
    std::shared_ptr<ParkingSpace> findSpace(const std::string& spaceId) const;
    const std::vector<std::shared_ptr<GateBarrier>>& getGates() const { return gates_; }
    void addGate(const std::shared_ptr<GateBarrier>& gate);

private:
    std::string makeSpaceId(int number) const;

    std::string zoneId_;
    std::string name_;
    int capacity_;
    int occupiedCount_ = 0;
    std::vector<std::string> allowedCategories_;
    bool reservationEnabled_ = false;
    double latitude_ = 0.0;
    double longitude_ = 0.0;

    std::vector<std::shared_ptr<ParkingSpace>> spaces_;
    std::vector<std::shared_ptr<GateBarrier>> gates_;

    friend class JsonDataStore;
};
