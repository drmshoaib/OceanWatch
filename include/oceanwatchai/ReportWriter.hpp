#pragma once

#include "oceanwatchai/AnalysisEvent.hpp"
#include "oceanwatchai/AnalysisConfig.hpp"
#include "oceanwatchai/ProtectedAreaProximity.hpp"
#include "oceanwatchai/RiskScoringEngine.hpp"
#include "oceanwatchai/RunMetadata.hpp"
#include "oceanwatchai/TrackFeatures.hpp"

#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace oceanwatchai {

class OutputWriteError final : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

struct VesselAnalysisReport {
    TrackFeatures features;
    RiskScoreResult risk_score;
    std::optional<ProtectedAreaProximityResult> protected_area_result;
    std::vector<AnalysisEvent> events;
};

struct ReportMetadata {
    std::filesystem::path ais_path;
    std::optional<std::filesystem::path> protected_areas_path;
    std::size_t ais_point_count{};
    std::size_t ais_warning_count{};
    std::size_t protected_area_count{};
    ProtectedAreaConfig protected_area_config;
    std::optional<RunMetadata> run_metadata;
};

void write_csv_report(
    const std::filesystem::path& output_path,
    const std::vector<VesselAnalysisReport>& reports,
    ProtectedAreaConfig protected_area_config = ProtectedAreaConfig{});
void write_markdown_report(
    const std::filesystem::path& output_path,
    const ReportMetadata& metadata,
    const std::vector<VesselAnalysisReport>& reports);

} // namespace oceanwatchai
