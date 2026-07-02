#pragma once

#include "oceanwatchai/AnalysisConfig.hpp"
#include "oceanwatchai/AnalysisEvent.hpp"
#include "oceanwatchai/VesselTrack.hpp"

#include <vector>

namespace oceanwatchai {

class EventDetector {
public:
    explicit EventDetector(const AnalysisConfig& config);

    [[nodiscard]] std::vector<AnalysisEvent> detect_events(const VesselTrack& track) const;

private:
    AnalysisConfig config_;
};

[[nodiscard]] std::vector<AnalysisEvent> detect_analysis_events(
    const VesselTrack& track,
    const AnalysisConfig& config);

} // namespace oceanwatchai
