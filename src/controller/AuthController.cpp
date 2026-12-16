#include "AuthController.h"

#include "Administrator.h"
#include "Faculty.h"
#include "Notification.h"
#include "ParkingSystem.h"
#include "SecurityPersonnel.h"
#include "Staff.h"
#include "Student.h"
#include "UniversityManager.h"
#include "support/ParkingRules.h"
#include "support/TextUtil.h"

#include <random>

AuthController::AuthController(ControllerContext& context) : context_(context) {}

std::string AuthController::issueCode(std::map<std::string, std::string>& store, const std::string& email) {
    static std::mt19937 engine{std::random_device{}()};
    std::uniform_int_distribution<int> digits(100000, 999999);
    const std::string code = std::to_string(digits(engine));
    store[TextUtil::toLower(TextUtil::trim(email))] = code;
    return code;
}

// ------------------------------------------------------------ UC-01 / FR-01 ---
OpResult AuthController::registerAccount(const std::string& universityId, const std::string& email,
                                         const std::string& phone, const std::string& password,
                                         const std::string& confirmPassword, const std::string& role) {
    ParkingSystem& system = context_.system();
    if (TextUtil::trim(universityId).empty() || TextUtil::trim(email).empty())
        return OpResult::failure("Enter your university ID and university e-mail.");
    if (password != confirmPassword) return OpResult::failure("The two passwords do not match.");

    // FR-02 / UC-01 3a: validate against the university directory.
    const auto record = system.directory().verify(universityId, email);
    if (!record)
        return OpResult::failure("Invalid university credentials: the ID and e-mail do not match the university "
                                 "directory.");
    if (record->category != role)
        return OpResult::failure("The university directory lists you as " + record->category +
                                 ". Please register with that role.");
    if (system.findUserByUniversityId(record->universityId) || system.findUserByEmail(record->email))
        return OpResult::failure("An account already exists for this university ID. Please log in.");

    const std::string userId = system.nextId("USR");
    std::shared_ptr<User> user;
    if (record->category == ParkingRules::kStudent)
        user = std::make_shared<Student>(userId, record->program, record->academicYear);
    else if (record->category == ParkingRules::kFaculty)
        user = std::make_shared<Faculty>(userId, record->department, record->rank);
    else if (record->category == ParkingRules::kStaff)
        user = std::make_shared<Staff>(userId, record->staffId, record->unit);
    else
        return OpResult::failure("Unsupported role.");

    if (!user->registerAccount(record->universityId, record->email, password))
        return OpResult::failure("The password must be at least " + std::to_string(ParkingRules::kMinPasswordLength) +
                                 " characters long and contain a letter and a digit.");
    user->setFullName(record->fullName);
    user->setPhone(TextUtil::trim(phone).empty() ? record->phone : TextUtil::trim(phone));
    user->setRfidCardId(record->rfidCardId);   // FR-14: the registered university RFID card
    system.addUser(user);

    const std::string code = issueCode(verificationCodes_, record->email);
    system.notifyExternal(record->fullName, record->email,
                          "Your Erkenly verification code is " + code + ". Enter it to activate your account.",
                          Notification::kEmail);
    context_.commit();
    return OpResult::success("Account created for " + record->fullName + ". A verification code was sent to " +
                             record->email + " (see Simulator > Outbox).");
}

OpResult AuthController::verifyAccount(const std::string& email, const std::string& code) {
    ParkingSystem& system = context_.system();
    const auto user = system.findUserByEmail(email);
    if (!user) return OpResult::failure("No account is registered with this e-mail.");
    if (user->getAccountStatus() != User::kPendingVerification)
        return OpResult::failure("This account is already verified.");
    const std::string key = TextUtil::toLower(TextUtil::trim(email));
    const auto it = verificationCodes_.find(key);
    if (it == verificationCodes_.end())
        return OpResult::failure("No active verification code. Press \"Resend code\".");
    if (it->second != TextUtil::trim(code)) return OpResult::failure("Incorrect verification code.");

    user->verifyIdentity();
    verificationCodes_.erase(it);
    system.notifyUser(user, "Welcome to Erkenly, " + user->getFullName() + "! Your account is now active.",
                      Notification::kPortal);
    context_.commit();
    return OpResult::success("Account verified. You can now log in.");
}

OpResult AuthController::resendVerificationCode(const std::string& email) {
    ParkingSystem& system = context_.system();
    const auto user = system.findUserByEmail(email);
    if (!user || user->getAccountStatus() != User::kPendingVerification)
        return OpResult::failure("There is no unverified account with this e-mail.");
    const std::string code = issueCode(verificationCodes_, email);
    system.notifyExternal(user->getFullName(), user->getEmail(), "Your Erkenly verification code is " + code + ".",
                          Notification::kEmail);
    context_.commit();
    return OpResult::success("A new verification code was sent to " + user->getEmail() + ".");
}

// --------------------------------------------------------------- FR-03 / 04 ---
OpResult AuthController::login(const std::string& email, const std::string& password) {
    ParkingSystem& system = context_.system();
    LoginAttemptTracker& tracker = system.loginTracker();

    // FR-04: during the lock period even the correct password is rejected.
    if (tracker.isLocked(email))
        return OpResult::failure("This account is temporarily locked after " +
                                 std::to_string(ParkingRules::kMaxFailedLogins) +
                                 " failed attempts. Try again in " + std::to_string(tracker.remainingLockMinutes(email)) +
                                 " minute(s).");

    const auto user = system.findUserByEmail(email);
    if (!user) return OpResult::failure("Invalid e-mail or password.");
    if (user->getAccountStatus() == User::kPendingVerification)
        return OpResult::failure("This account is not verified yet. Enter the code sent to your e-mail.");
    if (!user->isActive())
        return OpResult::failure("This account is " + user->getAccountStatus() +
                                 ". Please contact the parking administration.");

    if (user->login(email, password)) {
        tracker.recordSuccess(email);
        currentUser_ = user;
        currentManager_.reset();
        context_.commit();
        return OpResult::success("Welcome, " + user->getFullName() + ".");
    }

    const bool lockedNow = tracker.recordFailure(email);
    if (lockedNow) {
        const std::string message = "Your Erkenly account was locked for " + std::to_string(ParkingRules::kLockMinutes) +
                                    " minutes after " + std::to_string(ParkingRules::kMaxFailedLogins) +
                                    " consecutive failed login attempts.";
        system.notifyUser(user, message, Notification::kEmail);
        system.notifyUser(user, message, Notification::kPortal);
        context_.commit();
        return OpResult::failure("Too many failed attempts. The account is locked for " +
                                 std::to_string(ParkingRules::kLockMinutes) + " minutes and the owner was notified.");
    }
    context_.commit();
    const int left = ParkingRules::kMaxFailedLogins - tracker.failures(email);
    return OpResult::failure("Invalid e-mail or password. " + std::to_string(left) +
                             " attempt(s) left before the account is locked.");
}

OpResult AuthController::managerLogin(const std::string& managerId, const std::string& password) {
    ParkingSystem& system = context_.system();
    if (!system.checkManagerPassword(managerId, password)) return OpResult::failure("Invalid manager ID or password.");
    currentUser_.reset();
    currentManager_ = system.findManager(managerId);
    return OpResult::success("Welcome, university management.");
}

void AuthController::logout() {
    if (currentUser_) currentUser_->logout();   // FR-05
    currentUser_.reset();
    currentManager_.reset();
}

// ------------------------------------------------------------------- FR-06 ---
OpResult AuthController::requestPasswordReset(const std::string& email) {
    ParkingSystem& system = context_.system();
    const auto user = system.findUserByEmail(email);
    if (!user) return OpResult::failure("No account is registered with this e-mail.");
    const std::string code = issueCode(resetCodes_, email);
    system.notifyExternal(user->getFullName(), user->getEmail(),
                          "Your Erkenly password-reset code is " + code + ". Ignore this message if you did not ask "
                          "for it.",
                          Notification::kEmail);
    context_.commit();
    return OpResult::success("A reset code was sent to " + user->getEmail() + " (see Simulator > Outbox).");
}

OpResult AuthController::resetPassword(const std::string& email, const std::string& code, const std::string& newPassword,
                                       const std::string& confirmPassword) {
    ParkingSystem& system = context_.system();
    const auto user = system.findUserByEmail(email);
    if (!user) return OpResult::failure("No account is registered with this e-mail.");
    const auto it = resetCodes_.find(TextUtil::toLower(TextUtil::trim(email)));
    if (it == resetCodes_.end() || it->second != TextUtil::trim(code))
        return OpResult::failure("Incorrect or expired reset code.");
    if (newPassword != confirmPassword) return OpResult::failure("The two passwords do not match.");
    if (!user->resetPassword(newPassword))
        return OpResult::failure("The password must be at least " + std::to_string(ParkingRules::kMinPasswordLength) +
                                 " characters long and contain a letter and a digit.");
    resetCodes_.erase(it);
    system.notifyUser(user, "Your password was changed.", Notification::kPortal);
    context_.commit();
    return OpResult::success("Password updated. Log in with your new password.");
}

// ----------------------------------------------------------------- session ---
AuthController::Role AuthController::currentRole() const {
    if (currentManager_) return Role::Manager;
    if (!currentUser_) return Role::None;
    if (std::dynamic_pointer_cast<Administrator>(currentUser_)) return Role::Administrator;
    if (std::dynamic_pointer_cast<SecurityPersonnel>(currentUser_)) return Role::Security;
    return Role::CampusUser;
}

std::shared_ptr<Administrator> AuthController::currentAdmin() const {
    return std::dynamic_pointer_cast<Administrator>(currentUser_);
}

std::shared_ptr<SecurityPersonnel> AuthController::currentOfficer() const {
    return std::dynamic_pointer_cast<SecurityPersonnel>(currentUser_);
}

std::string AuthController::currentDisplayName() const {
    if (currentManager_) return "University Management (" + currentManager_->getManagerId() + ")";
    if (currentUser_) return currentUser_->getFullName() + " - " + currentUser_->getCategory();
    return {};
}
