// SquachWatch-CYD -- the short names. See dex.h.
#include "dex.h"

namespace Dex {

// In type order (state.h): catalogueIndex() is the way in.
static const char* const SHORT[CATALOGUE_N] = {
    "FLOCK", "AXON", "GLASS", "SKIM", "RAVEN", "TAG", "DRONE", "ALPR", "CAM", "STAG",
    "GTAG", "TILE", "RING", "DEAUTH", "TWIN", "BEACON", "HACK", "LWAN", "MIC",
};

const char* shortName(DetectionType t) {
    const uint8_t i = catalogueIndex(t);
    return SHORT[i < CATALOGUE_N ? i : 0];
}

}  // namespace Dex
