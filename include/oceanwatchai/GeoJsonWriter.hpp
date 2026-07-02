#pragma once

#include "oceanwatchai/ReportWriter.hpp"
#include "oceanwatchai/VesselTrack.hpp"

#include <filesystem>
#include <vector>

namespace oceanwatchai {

void write_geojson_report(
    const std::filesystem::path& output_path,
    const std::vector<VesselTrack>& tracks,
    const std::vector<VesselAnalysisReport>& reports);

} // namespace oceanwatchai
