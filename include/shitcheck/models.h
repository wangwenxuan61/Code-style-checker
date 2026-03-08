#ifndef SHITCHECK_MODELS_H
#define SHITCHECK_MODELS_H

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace shitcheck {

struct Finding {
  std::string file;
  int line = 0;
  std::string language;
  std::string rule_id;
  std::string severity;
  std::string message;
  std::string evidence;
  std::string suggestion;
};

struct DimensionScores {
  double comment = 0.0;
  double naming = 0.0;
  double complexity = 0.0;
  double lint = 0.0;
  double antipattern = 0.0;
};

struct Weights {
  int comment = 25;
  int naming = 25;
  int complexity = 20;
  int lint = 20;
  int antipattern = 10;
};

struct ExternalLinterConfig {
  bool enabled = true;
  int timeout_sec = 8;
  std::map<std::string, std::string> commands;
};

struct AnalysisConfig {
  std::vector<std::string> include_patterns;
  std::vector<std::string> exclude_patterns;
  std::set<std::string> enabled_dimensions = {"comment", "naming", "complexity", "lint", "antipattern"};
  Weights weights;
  std::map<std::string, std::string> naming_style_overrides;
  ExternalLinterConfig external_linters;
};

struct SourceFile {
  std::filesystem::path path;
  std::string language;
  std::vector<std::string> lines;
};

struct FileAnalysisResult {
  std::filesystem::path path;
  std::string language;
  int total_lines = 0;
  int code_lines = 0;
  int comment_lines = 0;
  DimensionScores dimension_scores;
  std::vector<Finding> findings;
  bool lint_degraded = false;
};

struct ProjectReport {
  std::string version = "1.0";
  std::string scanned_at;
  std::filesystem::path project_root;
  double smell_score = 0.0;
  std::string grade;
  std::string fun_label;
  int files_scanned = 0;
  std::vector<std::string> languages;
  std::map<std::string, int> language_counts;
  DimensionScores dimension_scores;
  DimensionScores weighted_contributions;
  Weights weights_used;
  int total_weight = 100;
  std::set<std::string> enabled_dimensions;
  std::vector<Finding> findings;
  bool lint_degraded = false;
};

}  // namespace shitcheck

#endif
