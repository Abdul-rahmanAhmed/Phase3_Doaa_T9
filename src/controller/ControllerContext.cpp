#include "ControllerContext.h"

#include "ParkingSystem.h"
#include "persistence/IDataStore.h"
#include "support/TextUtil.h"

#include <filesystem>
#include <stdexcept>

namespace fs = std::filesystem;

ControllerContext::ControllerContext(ParkingSystem& system, IDataStore& store) : system_(system), store_(store) {}

void ControllerContext::commit() {
    store_.save(system_);
    if (listener_) listener_();
}

std::string ControllerContext::absolutePath(const std::string& relativeRef) const {
    if (relativeRef.empty()) return {};
    return (fs::path(store_.dataDirectory()) / fs::u8path(relativeRef)).string();
}

std::string ControllerContext::importFile(const std::string& sourcePath, const std::string& folder,
                                          const std::string& baseName) {
    const fs::path source = fs::u8path(sourcePath);
    if (!fs::exists(source) || !fs::is_regular_file(source))
        throw std::runtime_error("The selected file does not exist: " + sourcePath);
    const std::string extension = TextUtil::toLower(source.extension().string());
    const fs::path targetDir = fs::path(store_.dataDirectory()) / folder;
    fs::create_directories(targetDir);
    const std::string relative = folder + "/" + baseName + extension;
    fs::copy_file(source, fs::path(store_.dataDirectory()) / fs::u8path(relative),
                  fs::copy_options::overwrite_existing);
    return relative;
}

void ControllerContext::removeFile(const std::string& relativeRef) {
    if (relativeRef.empty()) return;
    std::error_code ignored;
    fs::remove(fs::path(store_.dataDirectory()) / fs::u8path(relativeRef), ignored);
}
