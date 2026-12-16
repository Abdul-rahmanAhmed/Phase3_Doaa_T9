#pragma once
// ---------------------------------------------------------------------------
// ParkingRules  (EXTRA support class)
//
// Single place for every business value the Phase 1/2 documents left
// unspecified.  The values were agreed with the project owner before
// implementation and are listed in README.md ("Business rules").
// Keeping them here satisfies the Open/Closed principle: changing a fee or
// a limit never requires touching the domain classes.
// ---------------------------------------------------------------------------
#include <string>
#include <vector>

namespace ParkingRules {

// --- user categories -------------------------------------------------------
inline const std::string kStudent = "Student";
inline const std::string kFaculty = "Faculty";
inline const std::string kStaff = "Staff";
inline const std::string kAdministrator = "Administrator";
inline const std::string kSecurity = "Security";
inline const std::string kVisitor = "Visitor";

// FR-10: registration / permit fee per category (EGP).
double registrationFee(const std::string& category);

// FR-09: maximum number of registered vehicles per category.
int maxVehicles(const std::string& category);

// Permit validity for university permits.
constexpr int kPermitValidityDays = 365;

// --- violations / fines (FR-39, FR-44) ------------------------------------
inline const std::string kUnauthorizedZone = "Unauthorized Zone";
inline const std::string kExpiredPermit = "Expired Permit";
inline const std::string kNoPermit = "No Permit";
inline const std::string kBlockingLane = "Blocking Lane";

const std::vector<std::string>& violationTypes();
bool isKnownViolationType(const std::string& type);
double fineAmount(const std::string& violationType);
bool isSafetyHazard(const std::string& violationType);
constexpr int kFineDueDays = 14;
// A plate with this many recorded violations (including the new one) is a
// "repeat offender" (FR-44).
constexpr int kRepeatOffenderThreshold = 3;

// --- reservations (FR-30, UC-05) -------------------------------------------
constexpr int kReservationGraceMinutes = 20;
constexpr int kReservationMaxLeadHours = 24;      // must start within the next 24 h
constexpr int kReservationMaxHours = 12;          // at most 12 h long
constexpr int kEarlyArrivalMinutes = 15;          // may enter up to 15 min early

// --- authentication (FR-04) -------------------------------------------------
constexpr int kMaxFailedLogins = 5;
constexpr int kLockMinutes = 15;
constexpr std::size_t kMinPasswordLength = 8;

// --- gate verification (FR-43) ----------------------------------------------
constexpr int kVerifierFailedAttemptLimit = 3;

// --- payments (SD-02: loop [gateway timeout & retries < 3]) -----------------
constexpr int kPaymentMaxAttempts = 3;

// --- vehicle registration document (UC-02 2a) ------------------------------
constexpr long long kMaxDocumentBytes = 5LL * 1024 * 1024;   // 5 MB
bool isAcceptedDocumentExtension(const std::string& fileName);  // pdf/jpg/jpeg/png

// --- zone status badge (UC-04 step 4) ---------------------------------------
constexpr double kNearlyFullRatio = 0.80;

} // namespace ParkingRules
