#pragma once
// ---------------------------------------------------------------------------
// ApiRouter  (EXTRA - controller for the mobile app)
//
// Answers the JSON requests of the Erkenly mobile app. The desktop app runs
// it behind a small HTTP server on the local Wi-Fi (MobileServer), so phones
// and the desktop work on the ONE copy of the data kept by the PC.
//
// * Pairing: a phone first sends the 6-digit pairing code shown on the PC
//   and receives a random session token; every other request carries it.
// * Each paired phone has its own session (its own AuthController and
//   feature controllers), so a student logged in on a phone and the admin
//   logged in on the PC never share a login.
// * Plain C++ (no Qt) so it is covered by the GoogleTest suite.
// ---------------------------------------------------------------------------
#include <map>
#include <memory>
#include <string>

#include "ControllerContext.h"

struct ApiRequest {
    std::string method;                         // GET | POST
    std::string path;                           // e.g. /api/login
    std::map<std::string, std::string> query;   // decoded query parameters
    std::string body;                           // JSON text (POST)
    std::string token;                          // X-Erkenly-Token header or ?token=
};

struct ApiResponse {
    int status = 200;
    std::string contentType = "application/json";
    std::string body;
};

class ApiRouter {
public:
    explicit ApiRouter(ControllerContext& context);
    ~ApiRouter();
    ApiRouter(const ApiRouter&) = delete;
    ApiRouter& operator=(const ApiRouter&) = delete;

    ApiResponse handle(const ApiRequest& request);

    const std::string& pairingCode() const { return pairingCode_; }
    void regeneratePairingCode();   // also disconnects every paired phone
    void disconnectAll();           // keeps the code; phones log in again
    std::size_t pairedDevices() const { return sessions_.size(); }

    static constexpr std::size_t kMaxSessions = 50;

private:
    struct Session;

    ApiResponse route(const std::string& method, const std::string& path, const ApiRequest& request, Session& session);
    std::string saveUpload(const std::string& fileName, const std::string& base64);

    ControllerContext& context_;
    std::string pairingCode_;
    std::map<std::string, std::unique_ptr<Session>> sessions_;   // token -> session
    unsigned long long sessionCounter_ = 0;
};
