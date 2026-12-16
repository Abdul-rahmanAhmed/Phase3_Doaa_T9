#pragma once
// Class diagram: UniversityPermit (generalization -> Permit)
// One permit per user (agreed rule): linked to the user's RFID card and
// shared by all of the user's approved vehicles.
#include "Permit.h"

class UniversityPermit : public Permit {
public:
    UniversityPermit(std::string permitId, std::string rfidCardId, Clock::TimePoint expiryDate);
    ~UniversityPermit() override;

    bool linkRFID(const std::string& cardId);
    std::string generatePermanentQR();
    std::string getCredentialType() const override;
    bool validateAccess(Clock::TimePoint at) const override;

    const std::string& getRfidCardId() const { return rfidCardId_; }

private:
    std::string rfidCardId_;

    friend class JsonDataStore;
};
