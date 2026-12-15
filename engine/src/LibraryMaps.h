#pragma once
// Internal: library note maps generated from the Drumverter engine catalog (see tools/gen_library_maps.py).
#include <array>
#include <vector>

#include "metalidim/Types.h"

namespace mdm {
namespace detail {

struct LibraryMapData {
    const char* id;
    const char* name;
    const char* vendor;
    const char* sourceId;  // engine id in the catalog
    std::array<int, kArticulationCount> notes;
    std::array<const char*, kArticulationCount> canon;  // catalog slot each note came from ("" = none)
};

const std::vector<LibraryMapData>& libraryMapData();

}  // namespace detail
}  // namespace mdm
