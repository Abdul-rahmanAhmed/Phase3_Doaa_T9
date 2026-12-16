#pragma once
// ---------------------------------------------------------------------------
// SampleAssets  (EXTRA - View support)
// On first run, draws a sample violation photo (PNG) and a sample vehicle
// registration license (PDF) inside the data folder so the demo data can
// reference real files without shipping binary assets in the repository.
// ---------------------------------------------------------------------------
#include <QString>

#include "persistence/SeedData.h"

namespace SampleAssets {
SeedAssets create(const QString& dataDirectory);
}
