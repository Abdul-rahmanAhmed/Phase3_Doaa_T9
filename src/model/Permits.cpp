// Implementation of the Permit hierarchy: Permit, UniversityPermit, VisitorPermit.
#include "Permit.h"
#include "UniversityPermit.h"
#include "VisitorPermit.h"
#include "support/PasswordHasher.h"
#include "support/TextUtil.h"

#include <random>
#include <sstream>
#include <utility>

namespace {
const std::string kQrSigningKey = "erkenly-campus-parking-qr-key";

std::string randomNonce() {
    static std::mt19937_64 engine{std::random_device{}()};
    std::uniform_int_distribution<unsigned long long> dist;
    std::ostringstream out;
    out << std::hex << (dist(engine) & 0xFFFFFFFFULL);
    return out.str();
}

std::string signature(const std::string& payload) {
    return PasswordHasher::sha256(kQrSigningKey + "|" + payload).substr(0, 16);
}
} // namespace

// ------------------------------------------------------------------ Permit --
Permit::Permit(std::string permitId, Clock::TimePoint expiryDate)
    : permitId_(std::move(permitId)),
      issueDate_(Clock::now()),
      expiryDate_(expiryDate),
      status_(kActive) {}

Permit::~Permit() = default;

std::string Permit::generateQRCode() {
    // Signed token: ERK|<type>|<permitId>|<validFrom>|<validTo>|<nonce>|<signature>
    // It contains the permitted access period (FR-34) and is unique per
    // permit (permit ID + random nonce) (FR-15).
    std::ostringstream payload;
    payload << "ERK|" << getCredentialType() << '|' << permitId_ << '|'
            << Clock::toEpochSeconds(validityStart()) << '|' << Clock::toEpochSeconds(expiryDate_)
            << '|' << randomNonce();
    qrCode_ = payload.str() + '|' + signature(payload.str());
    return qrCode_;
}

bool Permit::hasValidQrSignature(const std::string& token) {
    const auto bar = token.find_last_of('|');
    if (token.rfind("ERK|", 0) != 0 || bar == std::string::npos) return false;
    return signature(token.substr(0, bar)) == token.substr(bar + 1);
}

bool Permit::isValid() const { return validateAccess(Clock::now()); }

void Permit::revoke() { status_ = kRevoked; }

void Permit::expire() { status_ = kExpired; }

void Permit::suspend() {
    if (status_ == kActive) status_ = kSuspended;
}

void Permit::activate() { status_ = kActive; }

void Permit::renew(Clock::TimePoint newExpiry) {
    expiryDate_ = newExpiry;
    if (status_ == kExpired) status_ = kActive;
}

// -------------------------------------------------------- UniversityPermit --
UniversityPermit::UniversityPermit(std::string permitId, std::string rfidCardId,
                                   Clock::TimePoint expiryDate)
    : Permit(std::move(permitId), expiryDate), rfidCardId_(std::move(rfidCardId)) {}

UniversityPermit::~UniversityPermit() = default;

bool UniversityPermit::linkRFID(const std::string& cardId) {
    const std::string id = TextUtil::trim(cardId);
    if (id.empty()) return false;
    rfidCardId_ = id;
    return true;
}

std::string UniversityPermit::generatePermanentQR() { return generateQRCode(); }

std::string UniversityPermit::getCredentialType() const { return "UNIVERSITY"; }

bool UniversityPermit::validateAccess(Clock::TimePoint at) const {
    return status_ == kActive && at >= issueDate_ && at < expiryDate_;
}

// ----------------------------------------------------------- VisitorPermit --
VisitorPermit::VisitorPermit(std::string permitId, Clock::TimePoint from, Clock::TimePoint to)
    : Permit(std::move(permitId), to), validFrom_(from), validTo_(to) {
    status_ = kPending;   // becomes Active when the admin issues the pass
}

VisitorPermit::~VisitorPermit() = default;

std::string VisitorPermit::getCredentialType() const { return "VISITOR"; }

bool VisitorPermit::validateAccess(Clock::TimePoint at) const {
    return status_ == kActive && isWithinValidity(at);
}

bool VisitorPermit::isWithinValidity(Clock::TimePoint time) const {
    return time >= validFrom_ && time <= validTo_;
}

void VisitorPermit::setVisitorPlate(const std::string& plate) {
    visitorPlate_ = TextUtil::normalizePlate(plate);
}
