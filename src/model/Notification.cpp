#include "Notification.h"

#include <utility>

Notification::Notification(std::string notificationId, std::string message, std::string channel)
    : notificationId_(std::move(notificationId)),
      message_(std::move(message)),
      channel_(std::move(channel)) {}

Notification::~Notification() = default;

bool Notification::send() {
    if (message_.empty() || channel_.empty()) return false;
    sentAt_ = Clock::now();
    isRead_ = false;
    return true;
}

void Notification::markAsRead() { isRead_ = true; }
