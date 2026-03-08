#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "shitcheck/config.h"
#include "shitcheck/file_scanner.h"
#include "shitcheck/language_detector.h"
#include "shitcheck/reporter.h"
#include "shitcheck/rule_engine.h"
#include "shitcheck/score_engine.h"

namespace {

void PrintUsage() {
  std::cout << u8"用法:\n";
  std::cout << "  shitcheck scan <path> [--config .shitcheck.yml] [--json out/report.json] [--md out/report.md] [--min-grade C]\n";
  std::cout << "  shitcheck interactive [path] [--config .shitcheck.yml] [--json out/report.json] [--md out/report.md] [--min-grade C]\n";
  std::cout << "  shitcheck list-languages\n";
  std::cout << u8"\n提示: 不带参数直接运行会进入交互模式。\n";
}

std::string ToUpper(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::toupper(c));
  });
  return value;
}

bool IsValidGrade(const std::string& grade) {
  return grade == "A" || grade == "B" || grade == "C" || grade == "D" || grade == "E";
}

std::string Trim(const std::string& value) {
  const auto begin = value.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) {
    return "";
  }
  const auto end = value.find_last_not_of(" \t\r\n");
  return value.substr(begin, end - begin + 1);
}

std::string StripQuotes(std::string value) {
  value = Trim(value);
  if (value.size() >= 2) {
    const char first = value.front();
    const char last = value.back();
    if ((first == '"' && last == '"') || (first == '\'' && last == '\'')) {
      return value.substr(1, value.size() - 2);
    }
  }
  return value;
}

std::string TryPickFolderWithDialog() {
#ifdef _WIN32
  const char* command =
      "powershell -NoProfile -ExecutionPolicy Bypass -Command "
      "\"Add-Type -AssemblyName System.Windows.Forms; "
      "$dlg=New-Object System.Windows.Forms.FolderBrowserDialog; "
      "$dlg.Description='Select the project folder to scan'; "
      "$dlg.ShowNewFolderButton=$false; "
      "if($dlg.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK){$dlg.SelectedPath}\"";

  std::array<char, 512> buffer{};
  std::string output;
  FILE* pipe = _popen(command, "r");
  if (pipe == nullptr) {
    return "";
  }
  while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
    output += buffer.data();
  }
  _pclose(pipe);
  return StripQuotes(Trim(output));
#else
  return "";
#endif
}

struct ScanOptions {
  std::filesystem::path target_path;
  std::filesystem::path config_path;
  std::filesystem::path json_path;
  std::filesystem::path md_path;
  std::string min_grade;
};

int ExecuteScan(ScanOptions options) {
  if (!std::filesystem::exists(options.target_path)) {
    std::cerr << u8"目标路径不存在: " << options.target_path.generic_string() << "\n";
    return 1;
  }

  if (!options.min_grade.empty() && !IsValidGrade(options.min_grade)) {
    std::cerr << u8"等级阈值无效: " << options.min_grade << u8"（请使用 A-E）\n";
    return 1;
  }

  if (options.config_path.empty()) {
    const std::filesystem::path default_config = ".shitcheck.yml";
    if (std::filesystem::exists(default_config)) {
      options.config_path = default_config;
    }
  }

  if (options.md_path.empty()) {
    options.md_path = options.target_path / "shitcheck-report.md";
  }

  const shitcheck::AnalysisConfig config = options.config_path.empty()
                                               ? shitcheck::ConfigLoader::Default()
                                               : shitcheck::ConfigLoader::Load(options.config_path);

  shitcheck::FileScanner scanner(config);
  const std::vector<shitcheck::SourceFile> source_files = scanner.Scan(options.target_path);
  if (source_files.empty()) {
    std::cerr << u8"在该目录下未找到受支持的源码文件: " << options.target_path.generic_string() << "\n";
  }

  shitcheck::RuleEngine rule_engine(config);
  std::vector<shitcheck::FileAnalysisResult> file_results;
  file_results.reserve(source_files.size());
  for (const auto& source_file : source_files) {
    file_results.push_back(rule_engine.AnalyzeFile(source_file));
  }

  const shitcheck::ProjectReport report =
      shitcheck::ScoreEngine::BuildProjectReport(file_results, config, std::filesystem::absolute(options.target_path));
  shitcheck::Reporter::PrintSummary(report);

  if (!options.json_path.empty()) {
    if (shitcheck::Reporter::WriteJson(report, options.json_path)) {
      std::cout << u8"JSON 报告已写入: " << std::filesystem::absolute(options.json_path).generic_string() << "\n";
    } else {
      std::cerr << u8"写入 JSON 报告失败: " << options.json_path.generic_string() << "\n";
      return 1;
    }
  }

  if (!options.md_path.empty()) {
    if (shitcheck::Reporter::WriteMarkdown(report, options.md_path)) {
      std::cout << u8"Markdown 报告已写入: " << std::filesystem::absolute(options.md_path).generic_string() << "\n";
    } else {
      std::cerr << u8"写入 Markdown 报告失败: " << options.md_path.generic_string() << "\n";
      return 1;
    }
  }

  if (!options.min_grade.empty()) {
    const int current_rank = shitcheck::ScoreEngine::GradeRank(report.grade);
    const int threshold_rank = shitcheck::ScoreEngine::GradeRank(options.min_grade);
    if (current_rank > threshold_rank) {
      std::cerr << u8"等级门禁未通过: 当前=" << report.grade << u8", 阈值=" << options.min_grade << "\n";
      return 2;
    }
  }

  return 0;
}

int RunInteractive(int argc, char** argv, int start_index) {
  ScanOptions options;

  if (argc > start_index && std::string(argv[start_index]).rfind("--", 0) != 0) {
    options.target_path = std::filesystem::path(argv[start_index]);
    ++start_index;
  } else {
    std::cout << u8"已进入交互模式。\n";
    std::string input = TryPickFolderWithDialog();
    if (!input.empty()) {
      std::cout << u8"已选择目录: " << input << "\n";
    } else {
      std::cout << u8"请输入要扫描的项目目录（可直接拖拽文件夹到窗口）:\n> ";
      std::getline(std::cin, input);
      input = StripQuotes(input);
    }
    if (input.empty()) {
      std::cerr << u8"未选择目录。\n";
      return 1;
    }
    options.target_path = std::filesystem::path(input);
  }

  for (int i = start_index; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--config") {
      if (i + 1 >= argc) {
        std::cerr << "--config " << u8"需要一个文件路径。\n";
        return 1;
      }
      options.config_path = argv[++i];
    } else if (arg == "--json") {
      if (i + 1 >= argc) {
        std::cerr << "--json " << u8"需要一个文件路径。\n";
        return 1;
      }
      options.json_path = argv[++i];
    } else if (arg == "--md") {
      if (i + 1 >= argc) {
        std::cerr << "--md " << u8"需要一个文件路径。\n";
        return 1;
      }
      options.md_path = argv[++i];
    } else if (arg == "--min-grade") {
      if (i + 1 >= argc) {
        std::cerr << "--min-grade " << u8"需要一个 A-E 的等级。\n";
        return 1;
      }
      options.min_grade = ToUpper(argv[++i]);
    } else {
      std::cerr << u8"未知参数: " << arg << "\n";
      return 1;
    }
  }

  if (options.json_path.empty()) {
    options.json_path = options.target_path / "shitcheck-report.json";
  }
  if (options.md_path.empty()) {
    options.md_path = options.target_path / "shitcheck-report.md";
  }

  return ExecuteScan(options);
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
  SetConsoleOutputCP(CP_UTF8);
  SetConsoleCP(CP_UTF8);
#endif

  if (argc < 2) {
    return RunInteractive(argc, argv, 1);
  }

  const std::string command = argv[1];
  if (command == "list-languages") {
    std::vector<std::string> languages = shitcheck::LanguageDetector::SupportedLanguages();
    std::cout << u8"支持的语言（" << languages.size() << u8"）:\n";
    for (const auto& language : languages) {
      std::cout << "  - " << language << "\n";
    }
    return 0;
  }

  if (command == "interactive") {
    return RunInteractive(argc, argv, 2);
  }

  if (command != "scan") {
    std::cerr << u8"未知命令: " << command << "\n";
    PrintUsage();
    return 1;
  }

  if (argc < 3) {
    std::cerr << u8"scan 命令需要提供目标路径。\n";
    PrintUsage();
    return 1;
  }

  ScanOptions options;
  options.target_path = std::filesystem::path(argv[2]);

  for (int i = 3; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--config") {
      if (i + 1 >= argc) {
        std::cerr << "--config " << u8"需要一个文件路径。\n";
        return 1;
      }
      options.config_path = argv[++i];
    } else if (arg == "--json") {
      if (i + 1 >= argc) {
        std::cerr << "--json " << u8"需要一个文件路径。\n";
        return 1;
      }
      options.json_path = argv[++i];
    } else if (arg == "--md") {
      if (i + 1 >= argc) {
        std::cerr << "--md " << u8"需要一个文件路径。\n";
        return 1;
      }
      options.md_path = argv[++i];
    } else if (arg == "--min-grade") {
      if (i + 1 >= argc) {
        std::cerr << "--min-grade " << u8"需要一个 A-E 的等级。\n";
        return 1;
      }
      options.min_grade = ToUpper(argv[++i]);
    } else {
      std::cerr << u8"未知参数: " << arg << "\n";
      PrintUsage();
      return 1;
    }
  }

  return ExecuteScan(options);
}
