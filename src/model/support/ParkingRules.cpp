#include "ParkingRules.h"

#include <algorithm>
#include <cctype>

namespace ParkingRules {

double registrationFee(const std::string& category) {
    if (category == kStudent) return 300.0;
    if (category == kFaculty) return 200.0;
    if (category == kStaff) return 250.0;
    return 0.0;   // Administrators / security personnel do not pay.
}

int maxVehicles(const std::string& category) {
    if (category == kStudent) return 1;
    if (category == kFaculty) return 3;
    if (category == kStaff) return 2;
    return 1;
}

const std::vector<std::string>& violationTypes() {
    static const std::vector<std::string> types{kUnauthorizedZone, kExpiredPermit, kNoPermit,
                                                kBlockingLane};
    return types;
}

bool isKnownViolationType(const std::string& type) {
    const auto& types = violationTypes();
    return std::find(types.begin(), types.end(), type) != types.end();
}

double fineAmount(const std::string& violationType) {
    if (violationType == kUnauthorizedZone) return 200.0;
    if (violationType == kExpiredPermit) return 150.0;
    if (violationType == kNoPermit) return 250.0;
    if (violationType == kBlockingLane) return 300.0;
    return 0.0;
}

bool isSafetyHazard(const std::string& violationType) { return violationType == kBlockingLane; }

bool isAcceptedDocumentExtension(const std::string& fileName) {
    const auto dot = fileName.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string ext = fileName.substr(dot + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == "pdf" || ext == "jpg" || ext == "jpeg" || ext == "png";
}

} // namespace ParkingRules
