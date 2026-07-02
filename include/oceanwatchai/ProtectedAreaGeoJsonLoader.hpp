#pragma once

#include "oceanwatchai/ProtectedArea.hpp"

#include <filesystem>
#include <iosfwd>
#include <stdexcept>
#include <vector>

namespace oceanwatchai {

class ProtectedAreaGeoJsonError final : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Loads GeoJSON FeatureCollection inputs containing Polygon or MultiPolygon features.
// Missing feature names currently fall back to stable generated names; structured
// protected-area loader warnings are deferred until the CLI wiring step.
std::vector<ProtectedArea> load_protected_areas_geojson(std::istream& input);
std::vector<ProtectedArea> load_protected_areas_geojson(const std::filesystem::path& file_path);

} // namespace oceanwatchai
