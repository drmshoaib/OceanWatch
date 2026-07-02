#pragma once

#include "oceanwatchai/AisCsvLoader.hpp"
#include "oceanwatchai/AnalysisConfig.hpp"
#include "oceanwatchai/ReportWriter.hpp"
#include "oceanwatchai/RunMetadata.hpp"
#include "oceanwatchai/VesselTrack.hpp"

#include <filesystem>
#include <vector>

namespace oceanwatchai {

void write_json_report(
    const std::filesystem::path& output_path,
    const RunMetadata& run_metadata,
    const AnalysisConfig& config,
    const std::vector<VesselTrack>& tracks,
    const std::vector<VesselAnalysisReport>& reports,
    const std::vector<CsvWarning>& warnings);

} // namespace oceanwatchai
