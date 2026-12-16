#pragma once
// ---------------------------------------------------------------------------
// AuthController  (EXTRA - MVC controller)
// UC-01 Register Account & Authenticate, FR-01..FR-06, NFR-03 session.
// Verification and password-reset codes are e-mailed through the simulated
// outbox (shown in the simulator window).
// ---------------------------------------------------------------------------
#include <map>
#include <memory>
#include <string>

#include "ControllerContext.h"

class User;
class Administrator;
class SecurityPersonnel;
class UniversityManager;

class AuthController {
public:
    enum class Role { None, CampusUser, Administrator, Security, Manager };

    explicit AuthController(ControllerContext& context);

    OpResult registerAccount(const std::string& universityId, const std::string& email, const std::string& phone,
                             const std::string& password, const std::string& confirmPassword,
                             const std::string& role);
    OpResult verifyAccount(const std::string& email, const std::string& code);
    OpResult resendVerificationCode(const std::string& email);

    OpResult login(const std::string& email, const std::string& password);
    OpResult managerLogin(const std::string& managerId, const std::string& password);
    void logout();

    OpResult requestPasswordReset(const std::string& email);
    OpResult resetPassword(const std::string& email, const std::string& code, const std::string& newPassword,
                           const std::string& confirmPassword);

    // --- session (NFR-03 / NFR-04) ------------------------------------------
    Role currentRole() const;
    std::shared_ptr<User> currentUser() const { return currentUser_; }
    std::shared_ptr<Administrator> currentAdmin() const;
    std::shared_ptr<SecurityPersonnel> currentOfficer() const;
    std::shared_ptr<UniversityManager> currentManager() const { return currentManager_; }
    std::string currentDisplayName() const;

private:
    std::string issueCode(std::map<std::string, std::string>& store, const std::string& email);

    ControllerContext& context_;
    std::shared_ptr<User> currentUser_;
    std::shared_ptr<UniversityManager> currentManager_;
    std::map<std::string, std::string> verificationCodes_;   // email -> code
    std::map<std::string, std::string> resetCodes_;          // email -> code
};
