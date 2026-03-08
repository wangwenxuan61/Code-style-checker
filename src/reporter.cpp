#include "shitcheck/reporter.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace shitcheck {

namespace {

constexpr const char* kReset = "\x1b[0m";
constexpr const char* kBold = "\x1b[1m";
constexpr const char* kCyan = "\x1b[36m";
constexpr const char* kBlue = "\x1b[34m";
constexpr const char* kGreen = "\x1b[32m";
constexpr const char* kYellow = "\x1b[33m";
constexpr const char* kMagenta = "\x1b[35m";
constexpr const char* kRed = "\x1b[31m";
constexpr const char* kGray = "\x1b[90m";

constexpr std::size_t kBoxWidth = 118;

const std::vector<std::string> kDimensions = {"comment", "naming", "complexity", "lint", "antipattern"};

bool ColorsEnabled() {
  static const bool enabled = []() {
    const char* no_color = std::getenv("NO_COLOR");
    if (no_color != nullptr && std::string(no_color) != "") {
      return false;
    }
#ifdef _WIN32
    HANDLE stdout_handle = GetStdHandle(STD_OUTPUT_HANDLE);
    if (stdout_handle == INVALID_HANDLE_VALUE) {
      return false;
    }
    DWORD mode = 0;
    if (!GetConsoleMode(stdout_handle, &mode)) {
      return false;
    }
    mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    if (!SetConsoleMode(stdout_handle, mode)) {
      return false;
    }
    return true;
#else
    return true;
#endif
  }();
  return enabled;
}

std::string Paint(const std::string& text, const char* color_code, bool bold = false) {
  if (!ColorsEnabled()) {
    return text;
  }
  std::string output;
  if (bold) {
    output += kBold;
  }
  output += color_code;
  output += text;
  output += kReset;
  return output;
}

std::string Fit(const std::string& text, std::size_t width) {
  if (width == 0) {
    return "";
  }
  if (text.size() <= width) {
    return text + std::string(width - text.size(), ' ');
  }
  if (width <= 3) {
    return text.substr(0, width);
  }
  return text.substr(0, width - 3) + "...";
}

void PrintBoxTop(const std::string& title, const char* color) {
  const std::size_t inner_width = kBoxWidth - 2;
  std::string title_text = " " + title + " ";
  if (title_text.size() > inner_width) {
    title_text = title_text.substr(0, inner_width);
  }
  const std::size_t left = (inner_width - title_text.size()) / 2;
  const std::size_t right = inner_width - title_text.size() - left;
  std::string line = "+" + std::string(left, '-') + title_text + std::string(right, '-') + "+";
  std::cout << Paint(line, color, true) << "\n";
}

void PrintBoxRow(const std::string& text, const char* color = nullptr, bool bold = false) {
  const std::size_t inner = kBoxWidth - 4;
  std::string line = "| " + Fit(text, inner) + " |";
  if (color != nullptr) {
    std::cout << Paint(line, color, bold) << "\n";
  } else {
    std::cout << line << "\n";
  }
}

void PrintBoxBottom(const char* color) {
  std::string line = "+" + std::string(kBoxWidth - 2, '-') + "+";
  std::cout << Paint(line, color, true) << "\n";
}

std::string FormatScore(double value) {
  std::ostringstream out;
  out << std::fixed << std::setprecision(1) << value;
  return out.str();
}

const char* GradeColor(const std::string& grade) {
  if (grade == "A") {
    return kGreen;
  }
  if (grade == "B") {
    return kBlue;
  }
  if (grade == "C") {
    return kYellow;
  }
  if (grade == "D") {
    return kMagenta;
  }
  return kRed;
}

const char* ScoreColor(double score) {
  if (score <= 20.0) {
    return kGreen;
  }
  if (score <= 40.0) {
    return kBlue;
  }
  if (score <= 60.0) {
    return kYellow;
  }
  if (score <= 80.0) {
    return kMagenta;
  }
  return kRed;
}

std::string LocalizeDimension(const std::string& name) {
  if (name == "comment") {
    return std::string(u8"注释质量");
  }
  if (name == "naming") {
    return std::string(u8"命名规范");
  }
  if (name == "complexity") {
    return std::string(u8"复杂度");
  }
  if (name == "lint") {
    return std::string(u8"Lint 检查");
  }
  if (name == "antipattern") {
    return std::string(u8"反模式");
  }
  return name;
}

std::string LocalizeFindingMessage(const Finding& finding) {
  if (finding.rule_id == "antipattern.matlab.workspace_wipe") {
    return std::string(u8"检测到 MATLAB 清空工作区命令（如 clear all / clc）。");
  }
  if (finding.rule_id == "comment.function_header") {
    return std::string(u8"函数附近缺少说明性注释。");
  }
  if (finding.rule_id == "complexity.long_function") {
    return std::string(u8"函数体过长（超过 60 行），维护成本偏高。");
  }
  if (finding.rule_id == "antipattern.long_params") {
    return std::string(u8"函数参数过多，建议封装成结构体或对象。");
  }
  if (finding.rule_id == "antipattern.js.var") {
    return std::string(u8"检测到 var，建议改为 const/let。");
  }
  if (finding.rule_id == "antipattern.cpp.using_namespace_std") {
    return std::string(u8"不建议全局 using namespace std;");
  }
  if (finding.rule_id == "antipattern.empty_handler") {
    return std::string(u8"存在空异常处理块，异常被静默吞掉。");
  }
  if (finding.rule_id == "complexity.duplicate_snippet") {
    return std::string(u8"检测到重复代码片段，可考虑提取公共函数。");
  }
  if (finding.rule_id == "complexity.long_file") {
    return std::string(u8"文件过长，建议拆分模块。");
  }
  if (finding.rule_id == "naming.low_semantic") {
    return std::string(u8"命名语义较弱（如 tmp/foo 等）。");
  }
  if (finding.rule_id == "naming.python.snake_case") {
    return std::string(u8"Python 函数建议使用 snake_case。");
  }
  if (finding.rule_id == "naming.class.pascal") {
    return std::string(u8"类名建议使用 PascalCase。");
  }
  if (finding.rule_id == "naming.go.underscore") {
    return std::string(u8"Go 函数命名不建议使用下划线。");
  }
  if (finding.rule_id == "lint.external.missing") {
    return std::string(u8"外部 Linter 未安装，已自动降级继续扫描。");
  }
  if (finding.rule_id == "lint.external.timeout") {
    return std::string(u8"外部 Linter 执行超时，已自动降级继续扫描。");
  }
  if (finding.rule_id == "lint.external.error") {
    return std::string(u8"外部 Linter 报告错误。");
  }
  if (finding.rule_id == "lint.external.warning") {
    return std::string(u8"外部 Linter 报告警告。");
  }
  return finding.message;
}

std::string EscapeJson(const std::string& text) {
  std::ostringstream output;
  for (char ch : text) {
    switch (ch) {
      case '\\':
        output << "\\\\";
        break;
      case '"':
        output << "\\\"";
        break;
      case '\n':
        output << "\\n";
        break;
      case '\r':
        output << "\\r";
        break;
      case '\t':
        output << "\\t";
        break;
      default:
        output << ch;
        break;
    }
  }
  return output.str();
}

std::string GetDimensionFromRule(const std::string& rule_id) {
  const std::size_t split = rule_id.find('.');
  if (split == std::string::npos) {
    return "other";
  }
  const std::string dim = rule_id.substr(0, split);
  if (std::find(kDimensions.begin(), kDimensions.end(), dim) != kDimensions.end()) {
    return dim;
  }
  return "other";
}

double GetDimensionScore(const ProjectReport& report, const std::string& dimension) {
  if (dimension == "comment") {
    return report.dimension_scores.comment;
  }
  if (dimension == "naming") {
    return report.dimension_scores.naming;
  }
  if (dimension == "complexity") {
    return report.dimension_scores.complexity;
  }
  if (dimension == "lint") {
    return report.dimension_scores.lint;
  }
  if (dimension == "antipattern") {
    return report.dimension_scores.antipattern;
  }
  return 0.0;
}

double GetDimensionContribution(const ProjectReport& report, const std::string& dimension) {
  if (dimension == "comment") {
    return report.weighted_contributions.comment;
  }
  if (dimension == "naming") {
    return report.weighted_contributions.naming;
  }
  if (dimension == "complexity") {
    return report.weighted_contributions.complexity;
  }
  if (dimension == "lint") {
    return report.weighted_contributions.lint;
  }
  if (dimension == "antipattern") {
    return report.weighted_contributions.antipattern;
  }
  return 0.0;
}

int GetDimensionWeight(const ProjectReport& report, const std::string& dimension) {
  if (dimension == "comment") {
    return report.weights_used.comment;
  }
  if (dimension == "naming") {
    return report.weights_used.naming;
  }
  if (dimension == "complexity") {
    return report.weights_used.complexity;
  }
  if (dimension == "lint") {
    return report.weights_used.lint;
  }
  if (dimension == "antipattern") {
    return report.weights_used.antipattern;
  }
  return 0;
}

struct DimensionStats {
  int finding_count = 0;
  std::map<std::string, int> rule_counts;
};

std::map<std::string, DimensionStats> BuildDimensionStats(const ProjectReport& report) {
  std::map<std::string, DimensionStats> stats;
  for (const auto& dim : kDimensions) {
    stats[dim] = DimensionStats{};
  }

  for (const auto& finding : report.findings) {
    const std::string dim = GetDimensionFromRule(finding.rule_id);
    if (stats.find(dim) == stats.end()) {
      continue;
    }
    ++stats[dim].finding_count;
    ++stats[dim].rule_counts[finding.rule_id];
  }
  return stats;
}

std::string TopRulesSummary(const std::map<std::string, int>& rule_counts, std::size_t limit = 3) {
  if (rule_counts.empty()) {
    return std::string(u8"无");
  }
  std::vector<std::pair<std::string, int>> sorted(rule_counts.begin(), rule_counts.end());
  std::sort(sorted.begin(), sorted.end(), [](const auto& left, const auto& right) {
    if (left.second != right.second) {
      return left.second > right.second;
    }
    return left.first < right.first;
  });

  std::ostringstream out;
  const std::size_t actual = std::min(limit, sorted.size());
  for (std::size_t i = 0; i < actual; ++i) {
    if (i > 0) {
      out << "; ";
    }
    out << sorted[i].first << "(" << sorted[i].second << ")";
  }
  return out.str();
}

std::string BuildDimensionReason(const std::string& dimension, const std::map<std::string, DimensionStats>& stats) {
  auto it = stats.find(dimension);
  if (it == stats.end()) {
    return std::string(u8"依据不足");
  }
  std::ostringstream out;
  out << u8"相关问题 " << it->second.finding_count << u8" 条";
  if (!it->second.rule_counts.empty()) {
    out << u8"，主要命中: " << TopRulesSummary(it->second.rule_counts);
  }
  return out.str();
}

}  // namespace

void Reporter::PrintSummary(const ProjectReport& report) {
  std::string languages;
  if (report.languages.empty()) {
    languages = std::string(u8"（无）");
  } else {
    for (std::size_t i = 0; i < report.languages.size(); ++i) {
      if (i > 0) {
        languages += ", ";
      }
      languages += report.languages[i];
    }
  }

  const std::map<std::string, DimensionStats> stats = BuildDimensionStats(report);

  PrintBoxTop(std::string(u8"屎山代码体检报告"), kCyan);
  PrintBoxRow(std::string(u8"项目路径: ") + report.project_root.generic_string());
  PrintBoxRow(std::string(u8"扫描时间: ") + report.scanned_at);
  PrintBoxRow(std::string(u8"扫描文件数: ") + std::to_string(report.files_scanned));
  PrintBoxRow(std::string(u8"识别语言: ") + languages);
  PrintBoxRow(std::string(u8"屎气指数: ") + Paint(FormatScore(report.smell_score) + "/100", ScoreColor(report.smell_score), true));
  PrintBoxRow(std::string(u8"屎山等级: ") + Paint(report.grade, GradeColor(report.grade), true));
  PrintBoxRow(std::string(u8"风味点评: ") + Paint(report.fun_label, GradeColor(report.grade), true));
  if (report.lint_degraded) {
    PrintBoxRow(std::string(u8"提示: 外部 Linter 处于降级模式（工具缺失或超时）。"), kYellow, true);
  }
  PrintBoxBottom(kCyan);

  PrintBoxTop(std::string(u8"分项得分（每项满分100，总分满分100，加权计算）"), kBlue);
  PrintBoxRow(std::string(u8"总分公式: 总分 = Σ(分项分 × 权重) / 权重总和，当前权重总和=") + std::to_string(report.total_weight));
  for (const auto& dim : kDimensions) {
    if (report.enabled_dimensions.count(dim) == 0) {
      continue;
    }
    const double score = GetDimensionScore(report, dim);
    const double contribution = GetDimensionContribution(report, dim);
    const int weight = GetDimensionWeight(report, dim);

    std::ostringstream line;
    line << LocalizeDimension(dim) << u8": "
         << Paint(FormatScore(score) + "/100", ScoreColor(score), true)
         << u8" | 权重 " << weight
         << u8" | 对总分贡献 " << FormatScore(contribution);
    PrintBoxRow(line.str());
    PrintBoxRow(std::string(u8"  依据: ") + BuildDimensionReason(dim, stats), kGray);
  }
  PrintBoxBottom(kBlue);

  PrintBoxTop(std::string(u8"主要问题预览（终端仅展示前12条；完整清单见 Markdown 报告）"), kMagenta);
  if (report.findings.empty()) {
    PrintBoxRow(std::string(u8"未发现明显问题。"), kGreen);
  } else {
    const std::size_t limit = std::min<std::size_t>(12, report.findings.size());
    for (std::size_t i = 0; i < limit; ++i) {
      const auto& finding = report.findings[i];
      std::ostringstream headline;
      headline << (i + 1) << ". " << finding.rule_id << " | " << finding.file;
      if (finding.line > 0) {
        headline << ":" << finding.line;
      }
      PrintBoxRow(headline.str(), kMagenta);
      PrintBoxRow(std::string(u8"   -> ") + LocalizeFindingMessage(finding), kGray);
    }
    if (report.findings.size() > limit) {
      PrintBoxRow(std::string(u8"其余 ") + std::to_string(report.findings.size() - limit) + std::string(u8" 条问题已写入 Markdown 报告。"),
                  kGray);
    }
  }
  PrintBoxBottom(kMagenta);
  std::cout << "\n";
}

std::string Reporter::ToJson(const ProjectReport& report) {
  std::ostringstream out;
  out << "{\n";
  out << "  \"version\": \"" << EscapeJson(report.version) << "\",\n";
  out << "  \"scanned_at\": \"" << EscapeJson(report.scanned_at) << "\",\n";
  out << "  \"project_root\": \"" << EscapeJson(report.project_root.generic_string()) << "\",\n";
  out << "  \"summary\": {\n";
  out << "    \"smell_score\": " << std::fixed << std::setprecision(2) << report.smell_score << ",\n";
  out << "    \"grade\": \"" << EscapeJson(report.grade) << "\",\n";
  out << "    \"fun_label\": \"" << EscapeJson(report.fun_label) << "\",\n";
  out << "    \"files_scanned\": " << report.files_scanned << ",\n";
  out << "    \"languages\": [";
  for (std::size_t i = 0; i < report.languages.size(); ++i) {
    if (i > 0) {
      out << ", ";
    }
    out << "\"" << EscapeJson(report.languages[i]) << "\"";
  }
  out << "]\n";
  out << "  },\n";

  out << "  \"weights\": {\n";
  out << "    \"comment\": " << report.weights_used.comment << ",\n";
  out << "    \"naming\": " << report.weights_used.naming << ",\n";
  out << "    \"complexity\": " << report.weights_used.complexity << ",\n";
  out << "    \"lint\": " << report.weights_used.lint << ",\n";
  out << "    \"antipattern\": " << report.weights_used.antipattern << "\n";
  out << "  },\n";

  out << "  \"total_weight\": " << report.total_weight << ",\n";
  out << "  \"enabled_dimensions\": [";
  bool first_enabled = true;
  for (const auto& dim : report.enabled_dimensions) {
    if (!first_enabled) {
      out << ", ";
    }
    first_enabled = false;
    out << "\"" << EscapeJson(dim) << "\"";
  }
  out << "],\n";

  out << "  \"dimension_scores\": {\n";
  out << "    \"comment\": " << std::fixed << std::setprecision(2) << report.dimension_scores.comment << ",\n";
  out << "    \"naming\": " << std::fixed << std::setprecision(2) << report.dimension_scores.naming << ",\n";
  out << "    \"complexity\": " << std::fixed << std::setprecision(2) << report.dimension_scores.complexity << ",\n";
  out << "    \"lint\": " << std::fixed << std::setprecision(2) << report.dimension_scores.lint << ",\n";
  out << "    \"antipattern\": " << std::fixed << std::setprecision(2) << report.dimension_scores.antipattern << "\n";
  out << "  },\n";

  out << "  \"weighted_contributions\": {\n";
  out << "    \"comment\": " << std::fixed << std::setprecision(2) << report.weighted_contributions.comment << ",\n";
  out << "    \"naming\": " << std::fixed << std::setprecision(2) << report.weighted_contributions.naming << ",\n";
  out << "    \"complexity\": " << std::fixed << std::setprecision(2) << report.weighted_contributions.complexity
      << ",\n";
  out << "    \"lint\": " << std::fixed << std::setprecision(2) << report.weighted_contributions.lint << ",\n";
  out << "    \"antipattern\": " << std::fixed << std::setprecision(2) << report.weighted_contributions.antipattern
      << "\n";
  out << "  },\n";

  out << "  \"lint_degraded\": " << (report.lint_degraded ? "true" : "false") << ",\n";
  out << "  \"findings\": [\n";
  for (std::size_t i = 0; i < report.findings.size(); ++i) {
    const auto& finding = report.findings[i];
    out << "    {\n";
    out << "      \"file\": \"" << EscapeJson(finding.file) << "\",\n";
    out << "      \"line\": " << finding.line << ",\n";
    out << "      \"language\": \"" << EscapeJson(finding.language) << "\",\n";
    out << "      \"rule_id\": \"" << EscapeJson(finding.rule_id) << "\",\n";
    out << "      \"severity\": \"" << EscapeJson(finding.severity) << "\",\n";
    out << "      \"message\": \"" << EscapeJson(finding.message) << "\",\n";
    out << "      \"evidence\": \"" << EscapeJson(finding.evidence) << "\",\n";
    out << "      \"suggestion\": \"" << EscapeJson(finding.suggestion) << "\"\n";
    out << "    }";
    if (i + 1 < report.findings.size()) {
      out << ",";
    }
    out << "\n";
  }
  out << "  ]\n";
  out << "}\n";
  return out.str();
}

std::string Reporter::ToMarkdown(const ProjectReport& report) {
  const std::map<std::string, DimensionStats> stats = BuildDimensionStats(report);

  std::ostringstream out;
  out << "# 屎山代码体检报告\n\n";
  out << "- 项目路径: `" << report.project_root.generic_string() << "`\n";
  out << "- 扫描时间: `" << report.scanned_at << "`\n";
  out << "- 扫描文件数: `" << report.files_scanned << "`\n";
  out << "- 屎气指数: `" << std::fixed << std::setprecision(1) << report.smell_score << "/100`\n";
  out << "- 屎山等级: `" << report.grade << "`\n";
  out << "- 风味点评: " << report.fun_label << "\n\n";

  out << "## 分项得分说明\n\n";
  out << "> 每个分项满分 100，总分满分 100。\\\n"
      << "> 总分公式：`总分 = Σ(分项分 × 权重) / 权重总和`，当前权重总和 = `" << report.total_weight << "`。\n\n";

  out << "| 分项 | 分项分(0-100) | 权重 | 对总分贡献 | 相关问题数 | 主要命中规则 |\n";
  out << "|---|---:|---:|---:|---:|---|\n";
  for (const auto& dim : kDimensions) {
    if (report.enabled_dimensions.count(dim) == 0) {
      continue;
    }
    const auto stat_it = stats.find(dim);
    const int finding_count = (stat_it == stats.end()) ? 0 : stat_it->second.finding_count;
    const std::string top_rules = (stat_it == stats.end()) ? std::string(u8"无") : TopRulesSummary(stat_it->second.rule_counts);

    out << "| " << LocalizeDimension(dim) << " | "
        << std::fixed << std::setprecision(1) << GetDimensionScore(report, dim)
        << " | " << GetDimensionWeight(report, dim)
        << " | " << std::fixed << std::setprecision(1) << GetDimensionContribution(report, dim)
        << " | " << finding_count
        << " | " << top_rules << " |\n";
  }
  out << "\n";

  out << "## 全量问题清单（" << report.findings.size() << " 条）\n\n";
  if (report.findings.empty()) {
    out << "未发现明显问题。\n";
  } else {
    for (std::size_t i = 0; i < report.findings.size(); ++i) {
      const auto& finding = report.findings[i];
      out << "### " << (i + 1) << ". " << finding.rule_id << "\n\n";
      out << "- 文件: `" << finding.file;
      if (finding.line > 0) {
        out << ":" << finding.line;
      }
      out << "`\n";
      out << "- 语言: `" << finding.language << "`\n";
      out << "- 级别: `" << finding.severity << "`\n";
      out << "- 说明: " << LocalizeFindingMessage(finding) << "\n";
      if (!finding.suggestion.empty()) {
        out << "- 建议: " << finding.suggestion << "\n";
      }
      if (!finding.evidence.empty()) {
        out << "- 证据: `" << finding.evidence << "`\n";
      }
      out << "\n";
    }
  }

  return out.str();
}

bool Reporter::WriteJson(const ProjectReport& report, const std::filesystem::path& output_path) {
  std::error_code ec;
  const auto parent = output_path.parent_path();
  if (!parent.empty()) {
    std::filesystem::create_directories(parent, ec);
  }

  std::ofstream output(output_path);
  if (!output.is_open()) {
    return false;
  }
  output << ToJson(report);
  return output.good();
}

bool Reporter::WriteMarkdown(const ProjectReport& report, const std::filesystem::path& output_path) {
  std::error_code ec;
  const auto parent = output_path.parent_path();
  if (!parent.empty()) {
    std::filesystem::create_directories(parent, ec);
  }

  std::ofstream output(output_path);
  if (!output.is_open()) {
    return false;
  }
  output << ToMarkdown(report);
  return output.good();
}

}  // namespace shitcheck
