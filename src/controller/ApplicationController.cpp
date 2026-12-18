#include "ApplicationController.h"

#include "support/Clock.h"

ApplicationController::ApplicationController(std::unique_ptr<IDataStore> store)
    : store_(std::move(store)),
      context_(system_, *store_),
      auth_(context_),
      vehicles_(context_, auth_),
      parking_(context_, auth_),
      enforcement_(context_, auth_),
      visitors_(context_, auth_),
      admin_(context_, auth_),
      reports_(context_, auth_),
      simulation_(context_),
      api_(context_) {
    ParkingSystem::bind(&system_);
}

ApplicationController::~ApplicationController() {
    if (ParkingSystem::isBound() && &ParkingSystem::current() == &system_) ParkingSystem::bind(nullptr);
}

ApplicationController::StartResult ApplicationController::start(const SeedAssets& assets) {
    ParkingSystem::bind(&system_);
    if (store_->load(system_)) {
        system_.refresh();
        store_->save(system_);
        return StartResult::Loaded;
    }
    SeedData::populate(system_, assets);
    store_->save(system_);
    return StartResult::Seeded;
}

void ApplicationController::resetToDemoData(const SeedAssets& assets) {
    auth_.logout();
    vehicles_.cancelDraft();
    api_.disconnectAll();   // phone sessions refer to the old accounts
    Clock::reset();
    SeedData::populate(system_, assets);
    context_.commit();
}

std::vector<std::string> ApplicationController::tick() {
    auto changes = system_.refresh();
    if (!changes.empty()) context_.commit();
    return changes;
}
