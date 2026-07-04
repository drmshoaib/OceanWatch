#include "oceanwatchai/ReportWriter.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <ostream>
#include <stdexcept>
#include <string_view>

namespace oceanwatchai {
namespace {

void ensure_parent_directory(const std::filesystem::path& output_path)
{
    const auto parent = output_path.parent_path();
    if (!parent.empty()) {
        try {
            std::filesystem::create_directories(parent);
        } catch (const std::filesystem::filesystem_error& error) {
            throw OutputWriteError{"Unable to create report output directory: " + std::string{error.what()}};
        }
    }
}

[[nodiscard]] std::string csv_escape(std::string_view value)
{
    bool needs_quotes = false;
    for (const auto ch : value) {
        if (ch == ',' || ch == '"' || ch == '\n' || ch == '\r') {
            needs_quotes = true;
            break;
        }
    }

    if (!needs_quotes) {
        return std::string{value};
    }

    std::string escaped;
    escaped.reserve(value.size() + 2);
    escaped.push_back('"');
    for (const auto ch : value) {
        if (ch == '"') {
            escaped.push_back('"');
        }
        escaped.push_back(ch);
    }
    escaped.push_back('"');
    return escaped;
}

[[nodiscard]] std::string markdown_escape(std::string value)
{
    std::string escaped;
    escaped.reserve(value.size());
    for (const auto ch : value) {
        if (ch == '|') {
            escaped += "\\|";
        } else {
            escaped.push_back(ch);
        }
    }
    return escaped;
}

[[nodiscard]] std::string markdown_optional_path(const std::optional<std::filesystem::path>& path)
{
    if (!path) {
        return "None";
    }

    return "`" + markdown_escape(path->string()) + "`";
}

[[nodiscard]] std::string markdown_optional_text(const std::optional<std::string>& value)
{
    if (!value) {
        return "None";
    }

    return markdown_escape(*value);
}

[[nodiscard]] bool is_high_risk(const RiskScoreResult& risk_score)
{
    return risk_score.risk_band == RiskBand::High || risk_score.risk_band == RiskBand::Critical;
}

[[nodiscard]] double protected_area_score(
    const VesselAnalysisReport& report,
    const ProtectedAreaConfig& protected_area_config)
{
    if (!report.protected_area_result) {
        return 0.0;
    }

    const auto inside_score =
        report.protected_area_result->total_time_inside_hours() * protected_area_config.inside_score_per_hour;
    const auto near_score =
        report.protected_area_result->total_time_near_hours() * protected_area_config.near_score_per_hour;
    return std::clamp(inside_score + near_score, 0.0, 100.0);
}

[[nodiscard]] double anomaly_score(const VesselAnalysisReport& report)
{
    return report.risk_score.component_scores.route_anomaly;
}

[[nodiscard]] std::vector<VesselAnalysisReport> sorted_by_risk(const std::vector<VesselAnalysisReport>& reports)
{
    auto sorted = reports;
    std::sort(sorted.begin(), sorted.end(), [](const VesselAnalysisReport& lhs, const VesselAnalysisReport& rhs) {
        return lhs.risk_score.total_score > rhs.risk_score.total_score;
    });
    return sorted;
}

[[nodiscard]] std::vector<std::string> combined_explanations(const VesselAnalysisReport& report)
{
    auto explanations = report.risk_score.explanations;
    if (report.protected_area_result) {
        explanations.insert(
            explanations.end(),
            report.protected_area_result->explanations.begin(),
            report.protected_area_result->explanations.end());
    }
    return explanations;
}

[[nodiscard]] bool has_protected_area_summaries(const std::vector<VesselAnalysisReport>& reports)
{
    return std::any_of(reports.begin(), reports.end(), [](const VesselAnalysisReport& report) {
        return report.protected_area_result && !report.protected_area_result->visits.empty();
    });
}

[[nodiscard]] std::vector<const AnalysisEvent*> sorted_events(const std::vector<VesselAnalysisReport>& reports)
{
    std::vector<const AnalysisEvent*> events;
    for (const auto& report : reports) {
        for (const auto& event : report.events) {
            events.push_back(&event);
        }
    }

    std::sort(events.begin(), events.end(), [](const AnalysisEvent* lhs, const AnalysisEvent* rhs) {
        if (lhs->vessel_id != rhs->vessel_id) {
            return lhs->vessel_id < rhs->vessel_id;
        }
        if (lhs->start_time != rhs->start_time) {
            return lhs->start_time < rhs->start_time;
        }

        const auto lhs_type = analysis_event_type_to_string(lhs->event_type);
        const auto rhs_type = analysis_event_type_to_string(rhs->event_type);
        if (lhs_type != rhs_type) {
            return lhs_type < rhs_type;
        }

        return lhs->event_id < rhs->event_id;
    });

    return events;
}

[[nodiscard]] std::string event_time_window(const AnalysisEvent& event)
{
    if (event.start_time == event.end_time) {
        return event.start_time;
    }

    return event.start_time + " to " + event.end_time;
}

[[nodiscard]] std::string event_evidence_text(const AnalysisEvent& event)
{
    auto evidence = event.message;
    if (event.area_name) {
        evidence += " Protected area: " + *event.area_name;
        if (event.area_geometry_type) {
            evidence += " (" + std::string{geometry_type_to_string(*event.area_geometry_type)} + ")";
        }
        evidence += ".";
    }
    return evidence;
}

void write_markdown_protected_area_summaries(
    std::ostream& output,
    const std::vector<VesselAnalysisReport>& reports)
{
    if (!has_protected_area_summaries(reports)) {
        return;
    }

    output << "\n## Protected-Area Summaries\n\n";
    for (const auto& report : reports) {
        if (!report.protected_area_result || report.protected_area_result->visits.empty()) {
            continue;
        }

        output << "### " << markdown_escape(report.risk_score.vessel_id) << "\n\n";
        for (const auto& visit : report.protected_area_result->visits) {
            output << "- Area: " << markdown_escape(visit.area_name) << " ("
                   << geometry_type_to_string(visit.geometry_type) << ")"
                   << " - inside " << visit.time_inside_hours << " h"
                   << ", near " << visit.time_near_hours << " h"
                   << ", points inside " << visit.points_inside
                   << ", points near " << visit.points_near
                   << ", entered " << (visit.entered ? "yes" : "no") << "\n";
        }
        output << '\n';
    }
}

void write_markdown_event_evidence(
    std::ostream& output,
    const std::vector<VesselAnalysisReport>& reports)
{
    output << "\n## Event Evidence\n\n";

    const auto events = sorted_events(reports);
    if (events.empty()) {
        output << "No event-level evidence was detected.\n";
        return;
    }

    std::string current_vessel_id;
    for (const auto* event : events) {
        if (event->vessel_id != current_vessel_id) {
            if (!current_vessel_id.empty()) {
                output << '\n';
            }
            current_vessel_id = event->vessel_id;
            output << "### Vessel " << markdown_escape(current_vessel_id) << "\n\n";
            output << "| Severity | Event Type | Time Window | Evidence |\n";
            output << "|---|---|---|---|\n";
        }

        output << "| "
               << markdown_escape(std::string{analysis_event_severity_to_string(event->severity)}) << " | "
               << markdown_escape(std::string{analysis_event_type_to_string(event->event_type)}) << " | "
               << markdown_escape(event_time_window(*event)) << " | "
               << markdown_escape(event_evidence_text(*event)) << " |\n";
    }
}

template <typename Value>
void write_csv_value(std::ostream& output, const Value& value)
{
    output << value;
}

void write_csv_value(std::ostream& output, const std::string& value)
{
    output << csv_escape(value);
}

void write_csv_value(std::ostream& output, std::string_view value)
{
    output << csv_escape(value);
}

template <typename First, typename... Rest>
void write_csv_row(std::ostream& output, const First& first, const Rest&... rest)
{
    write_csv_value(output, first);
    ((output << ',', write_csv_value(output, rest)), ...);
    output << '\n';
}

} // namespace

void write_csv_report(
    const std::filesystem::path& output_path,
    const std::vector<VesselAnalysisReport>& reports,
    ProtectedAreaConfig protected_area_config)
{
    ensure_parent_directory(output_path);

    std::ofstream output{output_path};
    if (!output) {
        throw OutputWriteError{"Unable to open CSV report for writing: " + output_path.string()};
    }

    output << std::fixed << std::setprecision(3);
    write_csv_row(
        output,
        "vessel_id",
        "total_score",
        "risk_band",
        "loitering_score",
        "ais_gap_score",
        "low_speed_score",
        "turning_score",
        "protected_area_score",
        "anomaly_score");

    for (const auto& report : reports) {
        write_csv_row(
            output,
            report.risk_score.vessel_id,
            report.risk_score.total_score,
            risk_band_to_string(report.risk_score.risk_band),
            report.risk_score.component_scores.loitering,
            report.risk_score.component_scores.AIS_gap,
            report.risk_score.component_scores.low_speed,
            report.risk_score.component_scores.turning,
            protected_area_score(report, protected_area_config),
            anomaly_score(report));
    }
}

void write_markdown_report(
    const std::filesystem::path& output_path,
    const ReportMetadata& metadata,
    const std::vector<VesselAnalysisReport>& reports)
{
    ensure_parent_directory(output_path);

    std::ofstream output{output_path};
    if (!output) {
        throw OutputWriteError{"Unable to open Markdown report for writing: " + output_path.string()};
    }

    output << std::fixed << std::setprecision(2);
    const auto high_risk_count = std::count_if(reports.begin(), reports.end(), [](const VesselAnalysisReport& report) {
        return is_high_risk(report.risk_score);
    });
    const auto sorted_reports = sorted_by_risk(reports);

    output << "# OceanWatchAI Risk Report\n\n";
    output << "## Summary\n\n";
    output << "| Metric | Value |\n";
    output << "|---|---:|\n";
    output << "| AIS points loaded | " << metadata.ais_point_count << " |\n";
    output << "| AIS row warnings | " << metadata.ais_warning_count << " |\n";
    output << "| Vessels analysed | " << reports.size() << " |\n";
    output << "| Protected areas loaded | " << metadata.protected_area_count << " |\n";
    output << "| High or critical vessels | " << high_risk_count << " |\n\n";

    output << "AIS source: `" << markdown_escape(metadata.ais_path.string()) << "`\n\n";
    if (metadata.protected_areas_path) {
        output << "Protected-area source: `" << markdown_escape(metadata.protected_areas_path->string()) << "`\n\n";
    }

    if (metadata.run_metadata) {
        const auto& run = *metadata.run_metadata;
        output << "## Analysis Metadata\n\n";
        output << "| Field | Value |\n";
        output << "|---|---|\n";
        output << "| Run ID | " << markdown_escape(run.run_id) << " |\n";
        output << "| Generated at UTC | " << markdown_escape(run.generated_at) << " |\n";
        output << "| Software version | " << markdown_escape(run.software_version) << " |\n";
        output << "| Model version | " << markdown_escape(run.model_version) << " |\n";
        output << "| AIS input | `" << markdown_escape(run.ais_input_file.string()) << "` |\n";
        output << "| AIS input hash | " << markdown_escape(run.ais_input_hash) << " |\n";
        output << "| Protected areas input | " << markdown_optional_path(run.protected_areas_file) << " |\n";
        output << "| Protected areas hash | " << markdown_optional_text(run.protected_areas_hash) << " |\n";
        output << "| Config file | " << markdown_optional_path(run.config_file) << " |\n";
        output << "| Config hash | " << markdown_optional_text(run.config_hash) << " |\n";
        output << "| Total AIS rows | " << run.total_rows_read << " |\n";
        output << "| Valid AIS rows | " << run.valid_rows << " |\n";
        output << "| Skipped AIS rows | " << run.skipped_rows << " |\n";
        output << "| Vessels analysed | " << run.vessel_count << " |\n";
        output << "| Protected areas loaded | " << run.protected_area_count << " |\n";
        output << "| Warnings | " << run.warning_count << " |\n\n";
        if (!run.reproducibility_command.empty()) {
            output << "Reproducibility command:\n\n";
            output << "```powershell\n" << run.reproducibility_command << "\n```\n\n";
        }
    }

    output << "## Summary Table\n\n";
    output << "| Vessel ID | Score | Band | Loitering | AIS Gap | Low Speed | Turning | Protected Area | Anomaly |\n";
    output << "|---|---:|---|---:|---:|---:|---:|---:|---:|\n";
    for (const auto& report : sorted_reports) {
        output << "| " << markdown_escape(report.risk_score.vessel_id) << " | "
               << report.risk_score.total_score << " | "
               << risk_band_to_string(report.risk_score.risk_band) << " | "
               << report.risk_score.component_scores.loitering << " | "
               << report.risk_score.component_scores.AIS_gap << " | "
               << report.risk_score.component_scores.low_speed << " | "
               << report.risk_score.component_scores.turning << " | "
               << protected_area_score(report, metadata.protected_area_config) << " | "
               << anomaly_score(report) << " |\n";
    }

    output << "\n## Top Suspicious Vessels\n\n";
    output << "| Rank | Vessel ID | Score | Band |\n";
    output << "|---:|---|---:|---|\n";
    const auto top_count = std::min<std::size_t>(5, sorted_reports.size());
    for (std::size_t index = 0; index < top_count; ++index) {
        const auto& report = sorted_reports[index];
        output << "| " << (index + 1) << " | " << markdown_escape(report.risk_score.vessel_id) << " | "
               << report.risk_score.total_score << " | " << risk_band_to_string(report.risk_score.risk_band)
               << " |\n";
    }

    write_markdown_protected_area_summaries(output, sorted_reports);
    write_markdown_event_evidence(output, reports);

    output << "\n## High-Risk Explanations\n\n";
    if (high_risk_count == 0) {
        output << "No vessels reached the High or Critical risk bands in this run.\n";
    } else {
        for (const auto& report : sorted_reports) {
            if (!is_high_risk(report.risk_score)) {
                continue;
            }

            output << "### " << markdown_escape(report.risk_score.vessel_id) << "\n\n";
            output << "- Score: " << report.risk_score.total_score << " / 100\n";
            output << "- Band: " << risk_band_to_string(report.risk_score.risk_band) << "\n";
            for (const auto& explanation : combined_explanations(report)) {
                output << "- " << markdown_escape(explanation) << "\n";
            }
            output << '\n';
        }
    }

    output << "\n## Analyst Notes\n\n";
    output << "No analyst notes were recorded in this generated report.\n";

    output << "\n## Limitations\n\n";
    output << "- AIS timestamps are treated as UTC ISO-8601 strings.\n";
    output << "- Protected-area geometry uses lightweight approximations and is not a legal boundary determination.\n";
    output << "- Protected-area score is report-only and is not currently part of the risk total.\n";
    output << "- Anomaly score reflects the current route-anomaly component or proxy, depending on pipeline input.\n";
    output << "- Rule-based scores are deterministic prototype indicators, not enforcement-grade classifications.\n";
}

} // namespace oceanwatchai
