#pragma once
// ---------------------------------------------------------------------------
// TextUtil  (EXTRA helper) - small string helpers shared by the model.
// ---------------------------------------------------------------------------
#include <string>
#include <vector>

namespace TextUtil {

std::string trim(const std::string& text);
std::string toLower(std::string text);
std::string toUpper(std::string text);

// License plates are compared in a canonical form: trimmed, upper-case,
// with runs of white space collapsed to a single space.
std::string normalizePlate(const std::string& plate);

std::string join(const std::vector<std::string>& parts, const std::string& separator);
std::vector<std::string> split(const std::string& text, char separator);

std::string formatMoney(double amount);   // "300.00 EGP"

bool looksLikeEmail(const std::string& email);

} // namespace TextUtil
