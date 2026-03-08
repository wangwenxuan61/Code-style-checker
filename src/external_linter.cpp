#include "shitcheck/external_linter.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <sstream>

namespace shitcheck {

namespace {

std::string ToLower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return value;
}

std::string ReplaceAll(std::string input, const std::string& from, const std::string& to) {
  std::size_t position = 0;
  while ((position = input.find(from, position)) != std::string::npos) {
    input.replace(position, from.size(), to);
    position += to.size();
  }
  return input;
}

std::vector<std::string> SplitLines(const std::string& text) {
  std::vector<std::string> lines;
  std::istringstream input(text);
  std::string line;
  while (std::getline(input, line)) {
    lines.push_back(line);
  }
  return lines;
}

double Clamp(double value, double minimum, double maximum) {
  if (value < minimum) {
    return minimum;
  }
  if (value > maximum) {
    return maximum;
  }
  return value;
}

}  // namespace

ExternalLinterRunner::ExternalLinterRunner(const AnalysisConfig& config) : config_(config) {
  default_templates_ = {
      {"python", "pylint \"{file}\""},
      {"c", "clang-tidy \"{file}\" --"},
      {"c/c++", "clang-tidy \"{file}\" --"},
      {"c++", "clang-tidy \"{file}\" --"},
      {"javascript", "eslint \"{file}\" -f unix"},
      {"typescript", "eslint \"{file}\" -f unix"},
      {"java", "checkstyle \"{file}\""},
      {"c#", "dotnet format --verify-no-changes \"{file}\""},
      {"go", "golangci-lint run \"{file}\""},
      {"shell", "shellcheck \"{file}\""},
  };
}

LintResult ExternalLinterRunner::Analyze(const SourceFile& source_file) {
  LintResult result;
  if (!config_.external_linters.enabled) {
    return result;
  }

  const std::string command_template = ResolveTemplate(source_file.language);
  if (command_template.empty()) {
    return result;
  }

  const std::string command = SubstituteFile(command_template, source_file.path.string()) + " 2>&1";
  const auto [exit_code, output] = RunCommand(command);
  if (LooksLikeMissingTool(output)) {
    result.degraded = true;
    result.smell_score = 15.0;
    Finding finding;
    finding.file = source_file.path.generic_string();
    finding.line = 0;
    finding.language = source_file.language;
    finding.rule_id = "lint.external.missing";
    finding.severity = "info";
    finding.message = "External linter tool not found; scanner auto-degraded.";
    finding.evidence = command_template;
    finding.suggestion = "Install tool or keep fallback mode.";
    result.findings.push_back(std::move(finding));
    return result;
  }

  result.smell_score = ParseSmellScore(output, &result.findings, source_file);
  if (exit_code != 0 && result.findings.empty()) {
    result.smell_score = std::max(result.smell_score, 10.0);
  }
  return result;
}

std::string ExternalLinterRunner::ResolveTemplate(const std::string& language) const {
  const std::string key = ToLower(language);
  auto custom = config_.external_linters.commands.find(key);
  if (custom != config_.external_linters.commands.end()) {
    return custom->second;
  }
  auto defaults = default_templates_.find(key);
  if (defaults != default_templates_.end()) {
    return defaults->second;
  }
  return "";
}

std::string ExternalLinterRunner::SubstituteFile(const std::string& command_template,
                                                 const std::string& file_path) const {
  return ReplaceAll(command_template, "{file}", file_path);
}

std::pair<int, std::string> ExternalLinterRunner::RunCommand(const std::string& command) const {
  std::array<char, 512> buffer{};
  std::string output;

#ifdef _WIN32
  FILE* pipe = _popen(command.c_str(), "r");
#else
  FILE* pipe = popen(command.c_str(), "r");
#endif
  if (pipe == nullptr) {
    return {-1, "failed to start process"};
  }

  while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
    output += buffer.data();
  }

#ifdef _WIN32
  int exit_code = _pclose(pipe);
#else
  int exit_code = pclose(pipe);
#endif
  return {exit_code, output};
}

bool ExternalLinterRunner::LooksLikeMissingTool(const std::string& output) const {
  const std::string normalized = ToLower(output);
  return normalized.find("not recognized as an internal or external command") != std::string::npos ||
         normalized.find("command not found") != std::string::npos ||
         normalized.find("no such file or directory") != std::string::npos ||
         normalized.find("could not find") != std::string::npos;
}

double ExternalLinterRunner::ParseSmellScore(const std::string& output,
                                             std::vector<Finding>* findings,
                                             const SourceFile& source_file) const {
  int warnings = 0;
  int errors = 0;

  const std::vector<std::string> lines = SplitLines(output);
  for (const auto& raw_line : lines) {
    const std::string line = ToLower(raw_line);
    if (line.find("warning") != std::string::npos) {
      ++warnings;
      if (findings->size() < 10) {
        Finding finding;
        finding.file = source_file.path.generic_string();
        finding.line = 0;
        finding.language = source_file.language;
        finding.rule_id = "lint.external.warning";
        finding.severity = "warning";
        finding.message = "External linter warning.";
        finding.evidence = raw_line;
        finding.suggestion = "Review warning and align with language style guide.";
        findings->push_back(std::move(finding));
      }
    } else if (line.find("error") != std::string::npos || line.find("fatal") != std::string::npos) {
      ++errors;
      if (findings->size() < 10) {
        Finding finding;
        finding.file = source_file.path.generic_string();
        finding.line = 0;
        finding.language = source_file.language;
        finding.rule_id = "lint.external.error";
        finding.severity = "error";
        finding.message = "External linter error.";
        finding.evidence = raw_line;
        finding.suggestion = "Fix hard errors before further refactoring.";
        findings->push_back(std::move(finding));
      }
    }
  }

  const double score = (errors * 12.0) + (warnings * 4.0);
  return Clamp(score, 0.0, 100.0);
}

}  // namespace shitcheck
