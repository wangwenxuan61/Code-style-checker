#include "shitcheck/file_scanner.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <regex>
#include <set>

#include "shitcheck/language_detector.h"

namespace shitcheck {

namespace {

std::string ToLower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return value;
}

std::string GlobToRegex(const std::string& pattern) {
  std::string regex = "^";
  for (char ch : pattern) {
    switch (ch) {
      case '*':
        regex += ".*";
        break;
      case '?':
        regex += '.';
        break;
      case '.':
      case '\\':
      case '+':
      case '^':
      case '$':
      case '(':
      case ')':
      case '[':
      case ']':
      case '{':
      case '}':
      case '|':
        regex += '\\';
        regex += ch;
        break;
      default:
        regex += ch;
        break;
    }
  }
  regex += "$";
  return regex;
}

bool MatchGlob(const std::string& pattern, const std::string& value) {
  try {
    const std::regex matcher(GlobToRegex(pattern), std::regex::icase);
    return std::regex_match(value, matcher);
  } catch (...) {
    return false;
  }
}

}  // namespace

FileScanner::FileScanner(const AnalysisConfig& config) : config_(config) {}

std::vector<SourceFile> FileScanner::Scan(const std::filesystem::path& root) const {
  std::vector<SourceFile> files;
  if (!std::filesystem::exists(root)) {
    return files;
  }

  const auto options = std::filesystem::directory_options::skip_permission_denied;
  std::error_code iteration_error;
  std::filesystem::recursive_directory_iterator it(root, options, iteration_error);
  std::filesystem::recursive_directory_iterator end;

  for (; it != end; it.increment(iteration_error)) {
    if (iteration_error) {
      iteration_error.clear();
      continue;
    }

    const auto& entry = *it;
    const auto current_path = entry.path();

    if (entry.is_directory()) {
      if (ShouldSkipDirectory(current_path)) {
        it.disable_recursion_pending();
      }
      continue;
    }

    if (!entry.is_regular_file()) {
      continue;
    }

    std::error_code ec;
    const auto relative = std::filesystem::relative(current_path, root, ec);
    if (ec) {
      continue;
    }
    if (!ShouldIncludeFile(relative)) {
      continue;
    }

    std::uintmax_t file_size = 0;
    file_size = std::filesystem::file_size(current_path, ec);
    if (ec || file_size > 2 * 1024 * 1024) {
      continue;
    }

    if (IsBinaryFile(current_path)) {
      continue;
    }

    std::vector<std::string> lines = ReadLines(current_path);
    const std::string first_line = lines.empty() ? "" : lines.front();
    const std::string language = LanguageDetector::Detect(current_path, first_line);
    if (language == "Unknown") {
      continue;
    }

    SourceFile source_file;
    source_file.path = current_path;
    source_file.language = language;
    source_file.lines = std::move(lines);
    files.push_back(std::move(source_file));
  }

  std::sort(files.begin(), files.end(), [](const SourceFile& left, const SourceFile& right) {
    return left.path.generic_string() < right.path.generic_string();
  });

  return files;
}

bool FileScanner::ShouldSkipDirectory(const std::filesystem::path& directory_path) const {
  static const std::set<std::string> ignored = {".git", "node_modules", "build", "dist", "target", "venv",
                                                 ".venv", "__pycache__", ".idea", ".vscode"};
  const std::string directory_name = ToLower(directory_path.filename().string());
  return ignored.find(directory_name) != ignored.end();
}

bool FileScanner::ShouldIncludeFile(const std::filesystem::path& relative_path) const {
  const std::string normalized = relative_path.generic_string();
  if (!config_.include_patterns.empty()) {
    bool matched = false;
    for (const auto& pattern : config_.include_patterns) {
      if (MatchGlob(pattern, normalized)) {
        matched = true;
        break;
      }
    }
    if (!matched) {
      return false;
    }
  }

  for (const auto& pattern : config_.exclude_patterns) {
    if (MatchGlob(pattern, normalized)) {
      return false;
    }
  }
  return true;
}

bool FileScanner::IsBinaryFile(const std::filesystem::path& file_path) const {
  std::ifstream input(file_path, std::ios::binary);
  if (!input.is_open()) {
    return true;
  }

  static constexpr std::size_t kProbeSize = 4096;
  char buffer[kProbeSize];
  input.read(buffer, static_cast<std::streamsize>(kProbeSize));
  const std::streamsize count = input.gcount();
  for (std::streamsize i = 0; i < count; ++i) {
    if (buffer[i] == '\0') {
      return true;
    }
  }
  return false;
}

std::vector<std::string> FileScanner::ReadLines(const std::filesystem::path& file_path) const {
  std::vector<std::string> lines;
  std::ifstream input(file_path);
  if (!input.is_open()) {
    return lines;
  }

  std::string line;
  while (std::getline(input, line)) {
    lines.push_back(line);
  }
  return lines;
}

}  // namespace shitcheck
