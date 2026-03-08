#include "shitcheck/score_engine.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <set>
#include <sstream>

namespace shitcheck {

namespace {

double Clamp(double value, double minimum, double maximum) {
  if (value < minimum) {
    return minimum;
  }
  if (value > maximum) {
    return maximum;
  }
  return value;
}

std::string TimestampNow() {
  const auto now = std::chrono::system_clock::now();
  const std::time_t current = std::chrono::system_clock::to_time_t(now);
  std::tm local_tm{};
#ifdef _WIN32
  localtime_s(&local_tm, &current);
#else
  localtime_r(&current, &local_tm);
#endif
  std::ostringstream output;
  output << std::put_time(&local_tm, "%Y-%m-%dT%H:%M:%S");
  return output.str();
}

int GetWeight(const Weights& weights, const std::string& dimension) {
  if (dimension == "comment") {
    return weights.comment;
  }
  if (dimension == "naming") {
    return weights.naming;
  }
  if (dimension == "complexity") {
    return weights.complexity;
  }
  if (dimension == "lint") {
    return weights.lint;
  }
  if (dimension == "antipattern") {
    return weights.antipattern;
  }
  return 0;
}

}  // namespace

ProjectReport ScoreEngine::BuildProjectReport(const std::vector<FileAnalysisResult>& file_results,
                                              const AnalysisConfig& config,
                                              const std::filesystem::path& project_root) {
  ProjectReport report;
  report.scanned_at = TimestampNow();
  report.project_root = project_root;
  report.files_scanned = static_cast<int>(file_results.size());
  report.weights_used = config.weights;
  report.enabled_dimensions = config.enabled_dimensions;

  std::set<std::string> language_set;
  double comment_sum = 0.0;
  double naming_sum = 0.0;
  double complexity_sum = 0.0;
  double lint_sum = 0.0;
  double antipattern_sum = 0.0;

  for (const auto& file_result : file_results) {
    language_set.insert(file_result.language);
    ++report.language_counts[file_result.language];
    comment_sum += file_result.dimension_scores.comment;
    naming_sum += file_result.dimension_scores.naming;
    complexity_sum += file_result.dimension_scores.complexity;
    lint_sum += file_result.dimension_scores.lint;
    antipattern_sum += file_result.dimension_scores.antipattern;
    report.lint_degraded = report.lint_degraded || file_result.lint_degraded;
    for (const auto& finding : file_result.findings) {
      report.findings.push_back(finding);
    }
  }

  report.languages = std::vector<std::string>(language_set.begin(), language_set.end());

  const int count = std::max(1, static_cast<int>(file_results.size()));
  report.dimension_scores.comment = Clamp(comment_sum / count, 0.0, 100.0);
  report.dimension_scores.naming = Clamp(naming_sum / count, 0.0, 100.0);
  report.dimension_scores.complexity = Clamp(complexity_sum / count, 0.0, 100.0);
  report.dimension_scores.lint = Clamp(lint_sum / count, 0.0, 100.0);
  report.dimension_scores.antipattern = Clamp(antipattern_sum / count, 0.0, 100.0);

  const std::vector<std::string> dimensions = {"comment", "naming", "complexity", "lint", "antipattern"};
  int total_weight = 0;
  double weighted_sum = 0.0;
  for (const auto& dimension : dimensions) {
    if (config.enabled_dimensions.count(dimension) == 0) {
      continue;
    }
    const int weight = std::max(0, GetWeight(config.weights, dimension));
    total_weight += weight;

    if (dimension == "comment") {
      weighted_sum += report.dimension_scores.comment * weight;
    } else if (dimension == "naming") {
      weighted_sum += report.dimension_scores.naming * weight;
    } else if (dimension == "complexity") {
      weighted_sum += report.dimension_scores.complexity * weight;
    } else if (dimension == "lint") {
      weighted_sum += report.dimension_scores.lint * weight;
    } else if (dimension == "antipattern") {
      weighted_sum += report.dimension_scores.antipattern * weight;
    }
  }

  if (total_weight <= 0) {
    total_weight = 100;
  }

  report.total_weight = total_weight;
  auto enabled_weight = [&config](const std::string& dimension, int weight) {
    return config.enabled_dimensions.count(dimension) == 0 ? 0 : std::max(0, weight);
  };
  report.weighted_contributions.comment =
      report.dimension_scores.comment * enabled_weight("comment", config.weights.comment) / total_weight;
  report.weighted_contributions.naming =
      report.dimension_scores.naming * enabled_weight("naming", config.weights.naming) / total_weight;
  report.weighted_contributions.complexity =
      report.dimension_scores.complexity * enabled_weight("complexity", config.weights.complexity) / total_weight;
  report.weighted_contributions.lint =
      report.dimension_scores.lint * enabled_weight("lint", config.weights.lint) / total_weight;
  report.weighted_contributions.antipattern =
      report.dimension_scores.antipattern * enabled_weight("antipattern", config.weights.antipattern) / total_weight;

  report.smell_score = Clamp(weighted_sum / total_weight, 0.0, 100.0);
  report.grade = GradeFromScore(report.smell_score);
  report.fun_label = FunLabelFromGrade(report.grade);

  std::sort(report.findings.begin(), report.findings.end(), [](const Finding& left, const Finding& right) {
    auto rank = [](const std::string& severity) {
      if (severity == "error") {
        return 0;
      }
      if (severity == "warning") {
        return 1;
      }
      return 2;
    };
    if (rank(left.severity) != rank(right.severity)) {
      return rank(left.severity) < rank(right.severity);
    }
    if (left.file != right.file) {
      return left.file < right.file;
    }
    return left.line < right.line;
  });

  return report;
}

std::string ScoreEngine::GradeFromScore(double smell_score) {
  if (smell_score <= 19.0) {
    return "A";
  }
  if (smell_score <= 39.0) {
    return "B";
  }
  if (smell_score <= 59.0) {
    return "C";
  }
  if (smell_score <= 79.0) {
    return "D";
  }
  return "E";
}

int ScoreEngine::GradeRank(const std::string& grade) {
  if (grade == "A") {
    return 1;
  }
  if (grade == "B") {
    return 2;
  }
  if (grade == "C") {
    return 3;
  }
  if (grade == "D") {
    return 4;
  }
  if (grade == "E") {
    return 5;
  }
  return 99;
}

std::string ScoreEngine::FunLabelFromGrade(const std::string& grade) {
  if (grade == "A") {
    return std::string(u8"清新得像刚拖完地，几乎闻不到屎味。");
  }
  if (grade == "B") {
    return std::string(u8"有点味儿，但还没到捏鼻子跑路。");
  }
  if (grade == "C") {
    return std::string(u8"屎气开始上头，建议尽快打扫战场。");
  }
  if (grade == "D") {
    return std::string(u8"臭味浓度偏高，屎山已具雏形。");
  }
  return std::string(u8"生化级屎山，建议穿防护服再重构。");
}

}  // namespace shitcheck
