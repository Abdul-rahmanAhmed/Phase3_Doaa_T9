#include "UniversityDirectory.h"

#include "TextUtil.h"

void UniversityDirectory::addRecord(const DirectoryRecord& record) { records_.push_back(record); }

void UniversityDirectory::clear() { records_.clear(); }

std::optional<DirectoryRecord> UniversityDirectory::verify(const std::string& universityId,
                                                           const std::string& email) const {
    const std::string id = TextUtil::trim(universityId);
    const std::string mail = TextUtil::toLower(TextUtil::trim(email));
    for (const auto& record : records_) {
        if (record.universityId == id && TextUtil::toLower(record.email) == mail) return record;
    }
    return std::nullopt;
}
