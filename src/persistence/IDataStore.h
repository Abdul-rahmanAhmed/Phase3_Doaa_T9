#pragma once
// ---------------------------------------------------------------------------
// IDataStore  (EXTRA interface - persistence abstraction)
// Controllers depend on this interface, not on the JSON implementation
// (Dependency Inversion). Another store (e.g. SQLite) can be added without
// changing the model or the controllers (Open/Closed).
// ---------------------------------------------------------------------------
#include <string>

class ParkingSystem;

class IDataStore {
public:
    virtual ~IDataStore() = default;

    // Loads everything into `system`; returns false when no saved data exists yet.
    virtual bool load(ParkingSystem& system) = 0;
    virtual void save(const ParkingSystem& system) = 0;
    // Folder where documents/evidence files referenced by the data are kept.
    virtual std::string dataDirectory() const = 0;
};
