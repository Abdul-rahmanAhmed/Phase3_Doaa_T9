#pragma once
// ---------------------------------------------------------------------------
// SeedData  (EXTRA class)
// Creates the demo data used on first run: the simulated university
// directory, demo accounts for every role, parking zones with gates and
// sensors, and three days of gate history so reports have content.
// Everything is created through the real domain operations (registration,
// fee payment, admin approval, gate scans) so the data is consistent.
// ---------------------------------------------------------------------------
#include <string>

class ParkingSystem;

struct SeedAssets {
    std::string evidenceRef;     // sample violation photo (relative to the data folder)
    std::string licenseDocRef;   // sample vehicle registration license
};

class SeedData {
public:
    static void populate(ParkingSystem& system, const SeedAssets& assets);
};
