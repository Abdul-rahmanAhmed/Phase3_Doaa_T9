#pragma once
// ---------------------------------------------------------------------------
// ApplicationController  (EXTRA - MVC front controller)
// Owns the model root (ParkingSystem), the data store and the feature
// controllers, and drives start-up (load saved data or seed demo data) and
// the periodic time-based rules (FR-30 no-show release, overdue fines ...).
// ---------------------------------------------------------------------------
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "AdminController.h"
#include "ApiRouter.h"
#include "AuthController.h"
#include "ControllerContext.h"
#include "EnforcementController.h"
#include "ParkingController.h"
#include "ParkingSystem.h"
#include "ReportController.h"
#include "SimulationController.h"
#include "VehicleController.h"
#include "VisitorController.h"
#include "persistence/IDataStore.h"
#include "persistence/SeedData.h"

class ApplicationController {
public:
    enum class StartResult { Loaded, Seeded };

    explicit ApplicationController(std::unique_ptr<IDataStore> store);
    ~ApplicationController();
    ApplicationController(const ApplicationController&) = delete;
    ApplicationController& operator=(const ApplicationController&) = delete;

    // Loads the saved data, or creates the demo data on first run.
    StartResult start(const SeedAssets& assets);
    void resetToDemoData(const SeedAssets& assets);
    // Applies the time-driven rules; returns what changed.
    std::vector<std::string> tick();

    void setChangeListener(std::function<void()> listener) { context_.setChangeListener(std::move(listener)); }
    std::string dataDirectory() const { return store_->dataDirectory(); }

    ParkingSystem& system() { return system_; }
    ControllerContext& context() { return context_; }
    AuthController& auth() { return auth_; }
    VehicleController& vehicles() { return vehicles_; }
    ParkingController& parking() { return parking_; }
    EnforcementController& enforcement() { return enforcement_; }
    VisitorController& visitors() { return visitors_; }
    AdminController& admin() { return admin_; }
    ReportController& reports() { return reports_; }
    SimulationController& simulation() { return simulation_; }
    ApiRouter& api() { return api_; }   // requests from paired phones

private:
    std::unique_ptr<IDataStore> store_;
    ParkingSystem system_;
    ControllerContext context_;
    AuthController auth_;
    VehicleController vehicles_;
    ParkingController parking_;
    EnforcementController enforcement_;
    VisitorController visitors_;
    AdminController admin_;
    ReportController reports_;
    SimulationController simulation_;
    ApiRouter api_;
};
