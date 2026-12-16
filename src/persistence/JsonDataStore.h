#pragma once
// ---------------------------------------------------------------------------
// JsonDataStore  (EXTRA class - persistence implementation)
// Stores one human-readable JSON file per entity type in the data folder
// (users.json, vehicles.json, permits.json, zones.json, ...). Object links
// are saved as IDs and re-connected on load. Friend access to the entity
// classes lets it restore private state without public setters.
// ---------------------------------------------------------------------------
#include <string>

#include "IDataStore.h"

class JsonDataStore : public IDataStore {
public:
    explicit JsonDataStore(std::string dataDirectory);

    bool load(ParkingSystem& system) override;
    void save(const ParkingSystem& system) override;
    std::string dataDirectory() const override { return dataDirectory_; }

private:
    struct Codec;   // per-entity JSON conversion (defined in the .cpp)
    std::string dataDirectory_;
};
