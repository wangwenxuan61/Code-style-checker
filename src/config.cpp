#include "shitcheck/config.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <string>

namespace shitcheck {

namespace {

std::string Trim(const std::string& value) {
  const auto begin = value.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) {
    return "";
  }
  const auto end = value.find_last_not_of(" \t\r\n");
  return value.substr(begin, end - begin + 1);
}

std::string ToLower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return value;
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

bool ParseBool(const std::string& value, bool fallback) {
  const std::string normalized = ToLower(Trim(value));
  if (normalized == "true" || normalized == "yes" || normalized == "1") {
    return true;
  }
  if (normalized == "false" || normalized == "no" || normalized == "0") {
    return false;
  }
  return fallback;
}

int ParseInt(const std::string& value, int fallback) {
  try {
    return std::stoi(Trim(value));
  } catch (...) {
    return fallback;
  }
}

std::string StripInlineComment(const std::string& line) {
  bool in_single_quote = false;
  bool in_double_quote = false;
  for (size_t i = 0; i < line.size(); ++i) {
    const char ch = line[i];
    if (ch == '\'' && !in_double_quote) {
      in_single_quote = !in_single_quote;
    } else if (ch == '"' && !in_single_quote) {
      in_double_quote = !in_double_quote;
    } else if (ch == '#' && !in_single_quote && !in_double_quote) {
      return line.substr(0, i);
    }
  }
  return line;
}

}  // namespace

AnalysisConfig ConfigLoader::Default() {
  AnalysisConfig config;
  config.external_linters.commands = {
      {"python", "pylint \"{file}\""},
      {"c", "clang-tidy \"{file}\" --"},
      {"c++", "clang-tidy \"{file}\" --"},
      {"javascript", "eslint \"{file}\" -f unix"},
      {"typescript", "eslint \"{file}\" -f unix"},
      {"java", "checkstyle \"{file}\""},
      {"c#", "dotnet format --verify-no-changes \"{file}\""},
      {"go", "golangci-lint run \"{file}\""},
  };
  return config;
}

AnalysisConfig ConfigLoader::Load(const std::filesystem::path& config_path) {
  AnalysisConfig config = Default();
  if (config_path.empty() || !std::filesystem::exists(config_path)) {
    return config;
  }

  std::ifstream input(config_path);
  if (!input.is_open()) {
    return config;
  }

  std::string section;
  std::string subsection;
  bool enabled_dimensions_overridden = false;
  std::string line;
  while (std::getline(input, line)) {
    const std::string uncommented = StripInlineComment(line);
    const std::string trimmed = Trim(uncommented);
    if (trimmed.empty()) {
      continue;
    }

    size_t indent = 0;
    while (indent < line.size() && (line[indent] == ' ' || line[indent] == '\t')) {
      ++indent;
    }

    if (trimmed.back() == ':' && trimmed.find(':') == trimmed.size() - 1) {
      const std::string key = ToLower(Trim(trimmed.substr(0, trimmed.size() - 1)));
      if (indent == 0) {
        section = key;
        subsection.clear();
      } else if (section == "external_linters") {
        subsection = key;
      }
      continue;
    }

    if (trimmed.rfind("- ", 0) == 0) {
      const std::string item = StripQuotes(Trim(trimmed.substr(2)));
      if (section == "include") {
        config.include_patterns.push_back(item);
      } else if (section == "exclude") {
        config.exclude_patterns.push_back(item);
      } else if (section == "enabled_dimensions") {
        if (!enabled_dimensions_overridden) {
          config.enabled_dimensions.clear();
          enabled_dimensions_overridden = true;
        }
        config.enabled_dimensions.insert(ToLower(item));
      }
      continue;
    }

    const size_t split = trimmed.find(':');
    if (split == std::string::npos) {
      continue;
    }

    const std::string key = ToLower(Trim(trimmed.substr(0, split)));
    const std::string value = StripQuotes(Trim(trimmed.substr(split + 1)));

    if (section == "weights") {
      const int parsed = ParseInt(value, 0);
      if (key == "comment") {
        config.weights.comment = parsed;
      } else if (key == "naming") {
        config.weights.naming = parsed;
      } else if (key == "complexity") {
        config.weights.complexity = parsed;
      } else if (key == "lint") {
        config.weights.lint = parsed;
      } else if (key == "antipattern") {
        config.weights.antipattern = parsed;
      }
      continue;
    }

    if (section == "naming_style_overrides") {
      config.naming_style_overrides[key] = value;
      continue;
    }

    if (section == "external_linters") {
      if (subsection == "commands" || indent >= 4) {
        config.external_linters.commands[key] = value;
        continue;
      }
      if (key == "enabled") {
        config.external_linters.enabled = ParseBool(value, config.external_linters.enabled);
      } else if (key == "timeout_sec") {
        config.external_linters.timeout_sec = ParseInt(value, config.external_linters.timeout_sec);
      }
    }
  }

  if (!config.enabled_dimensions.empty()) {
    std::set<std::string> normalized;
    for (const auto& dimension : config.enabled_dimensions) {
      normalized.insert(ToLower(dimension));
    }
    config.enabled_dimensions = std::move(normalized);
  }

  return config;
}

}  // namespace shitcheck
