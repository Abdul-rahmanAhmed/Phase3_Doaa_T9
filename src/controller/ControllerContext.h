#pragma once
// ---------------------------------------------------------------------------
// ControllerContext + OpResult  (EXTRA controller-layer support)
// Shared by every controller: access to the model root, the data store,
// "commit" (persist + tell the views to refresh) and file import for the
// uploaded registration documents and violation photos.
// ---------------------------------------------------------------------------
#include <functional>
#include <string>

class ParkingSystem;
class IDataStore;

struct OpResult {
    bool ok = false;
    std::string message;

    static OpResult success(const std::string& message = {}) { return {true, message}; }
    static OpResult failure(const std::string& message) { return {false, message}; }
};

class ControllerContext {
public:
    ControllerContext(ParkingSystem& system, IDataStore& store);

    ParkingSystem& system() { return system_; }
    const ParkingSystem& system() const { return system_; }
    IDataStore& store() { return store_; }

    // Saves all data and notifies the views that the model changed.
    void commit();
    void setChangeListener(std::function<void()> listener) { listener_ = std::move(listener); }

    // Files referenced by the data are stored inside the data folder.
    std::string absolutePath(const std::string& relativeRef) const;
    // Copies `sourcePath` to <data>/<folder>/<baseName><extension>; returns the relative reference.
    std::string importFile(const std::string& sourcePath, const std::string& folder, const std::string& baseName);
    void removeFile(const std::string& relativeRef);

private:
    ParkingSystem& system_;
    IDataStore& store_;
    std::function<void()> listener_;
};
