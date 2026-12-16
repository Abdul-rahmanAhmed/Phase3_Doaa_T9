#pragma once
// ---------------------------------------------------------------------------
// DomainError  (EXTRA support class)
// Thrown by model classes when a business rule rejects an operation
// (duplicate plate, vehicle limit reached, zone full ...).  Controllers
// catch it and turn the message into feedback for the view.
// ---------------------------------------------------------------------------
#include <stdexcept>
#include <string>

class DomainError : public std::runtime_error {
public:
    explicit DomainError(const std::string& message) : std::runtime_error(message) {}
};
