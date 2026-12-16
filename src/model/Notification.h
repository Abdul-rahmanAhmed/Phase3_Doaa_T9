#pragma once
// Class diagram: Notification
#include <string>

#include "support/Clock.h"

class Notification {
public:
    static inline const std::string kSms = "SMS";
    static inline const std::string kPortal = "Portal";
    static inline const std::string kEmail = "Email";

    Notification(std::string notificationId, std::string message, std::string channel);
    ~Notification();

    bool send();
    void markAsRead();

    const std::string& getNotificationId() const { return notificationId_; }
    const std::string& getMessage() const { return message_; }
    const std::string& getChannel() const { return channel_; }
    Clock::TimePoint getSentAt() const { return sentAt_; }
    bool isRead() const { return isRead_; }

private:
    std::string notificationId_;
    std::string message_;
    std::string channel_;          // SMS | Portal | Email
    Clock::TimePoint sentAt_{};
    bool isRead_ = false;

    friend class JsonDataStore;
};
