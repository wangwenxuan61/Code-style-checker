#include "shitcheck/rule_engine.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <unordered_set>

namespace shitcheck {

namespace {

struct CommentSyntax {
  std::vector<std::string> single;
  std::string block_start;
  std::string block_end;
};

struct ParsedFeatures {
  int total_lines = 0;
  int code_lines = 0;
  int comment_lines = 0;
  int todo_count = 0;
  int function_count = 0;
  int missing_header_count = 0;
  int long_no_comment_blocks = 0;
  int identifier_total = 0;
  int bad_identifier_count = 0;
  int short_identifier_count = 0;
  std::map<std::string, int> style_counts;
  int long_function_count = 0;
  int max_nesting = 0;
  bool long_file = false;
  int duplicate_groups = 0;
  int magic_number_count = 0;
  int long_param_count = 0;
  int deep_condition_chain_count = 0;
  int empty_handler_count = 0;
  int using_namespace_std_count = 0;
  int python_non_snake_function_count = 0;
  int java_csharp_bad_class_count = 0;
  int js_var_count = 0;
  int go_underscore_func_count = 0;
  int matlab_workspace_wipe_count = 0;
};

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

double Clamp(double value, double minimum, double maximum) {
  if (value < minimum) {
    return minimum;
  }
  if (value > maximum) {
    return maximum;
  }
  return value;
}

bool StartsWith(const std::string& text, const std::string& prefix) {
  return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

bool IsBlank(const std::string& line) {
  return Trim(line).empty();
}

bool IsCoreCStyle(const std::string& language) {
  return language == "C" || language == "C++" || language == "C/C++" || language == "Java" || language == "C#" ||
         language == "JavaScript" || language == "TypeScript" || language == "Go";
}

CommentSyntax GetCommentSyntax(const std::string& language) {
  if (IsCoreCStyle(language) || language == "Rust" || language == "Kotlin" || language == "Swift") {
    return {{"//"}, "/*", "*/"};
  }
  if (language == "Python" || language == "Shell" || language == "Ruby" || language == "YAML" ||
      language == "TOML" || language == "Makefile" || language == "Config") {
    return {{"#"}, "", ""};
  }
  if (language == "MATLAB" || language == "TeX") {
    return {{"%"}, "", ""};
  }
  if (language == "SQL" || language == "Lua") {
    return {{"--"}, "/*", "*/"};
  }
  if (language == "HTML" || language == "XML") {
    return {{}, "<!--", "-->"};
  }
  return {{"//", "#"}, "/*", "*/"};
}

bool IsSnakeCase(const std::string& name) {
  static const std::regex kSnake("^[a-z][a-z0-9_]*$");
  return std::regex_match(name, kSnake);
}

bool IsCamelCase(const std::string& name) {
  static const std::regex kCamel("^[a-z]+(?:[A-Z][a-z0-9]*)*$");
  return std::regex_match(name, kCamel);
}

bool IsPascalCase(const std::string& name) {
  static const std::regex kPascal("^[A-Z][A-Za-z0-9]*$");
  return std::regex_match(name, kPascal);
}

bool IsUpperCase(const std::string& name) {
  static const std::regex kUpper("^[A-Z][A-Z0-9_]*$");
  return std::regex_match(name, kUpper);
}

std::string DetectNamingStyle(const std::string& name) {
  if (IsSnakeCase(name)) {
    return "snake_case";
  }
  if (IsCamelCase(name)) {
    return "camelCase";
  }
  if (IsPascalCase(name)) {
    return "PascalCase";
  }
  if (IsUpperCase(name)) {
    return "UPPER_CASE";
  }
  return "other";
}

bool IsKeyword(const std::string& id) {
  static const std::unordered_set<std::string> keywords = {
      "if",      "else",    "for",      "while",   "switch", "case",     "break",   "continue", "return",
      "class",   "struct",  "public",   "private", "protected", "static", "void",    "int",      "float",
      "double",  "char",    "bool",     "true",    "false",  "null",     "nullptr", "new",      "delete",
      "using",   "namespace", "include", "import", "package", "def",      "async",   "await",    "func",
      "function","var",     "let",      "const",   "this",   "super",    "try",     "catch",    "except",
      "finally", "raise",   "throw",    "throws",  "goto",   "do",       "enum",    "typedef",  "template",
      "interface", "extends", "implements", "in", "is", "not", "and", "or", "pass", "lambda", "with",
      "from",    "as",      "end",      "then",    "when",   "where",    "yield",   "global",   "local"};
  return keywords.find(ToLower(id)) != keywords.end();
}

bool LooksLikeFunction(const std::string& line, const std::string& language) {
  const std::string trimmed = Trim(line);
  if (trimmed.empty()) {
    return false;
  }

  if (language == "Python") {
    static const std::regex kPython(R"(^\s*(async\s+def|def)\s+[A-Za-z_][A-Za-z0-9_]*\s*\()");
    return std::regex_search(trimmed, kPython);
  }
  if (language == "MATLAB") {
    static const std::regex kMatlab(R"(^\s*function\b)");
    return std::regex_search(trimmed, kMatlab);
  }
  if (language == "Go") {
    static const std::regex kGo(R"(^\s*func\s+)");
    return std::regex_search(trimmed, kGo);
  }
  if (language == "JavaScript" || language == "TypeScript") {
    static const std::regex kJsFunction(
        R"(^\s*(?:async\s+)?function\s+[A-Za-z_$][A-Za-z0-9_$]*\s*\(|^\s*[A-Za-z_$][A-Za-z0-9_$]*\s*=\s*\(?.*\)?\s*=>)");
    return std::regex_search(trimmed, kJsFunction);
  }

  static const std::regex kCStyle(
      R"(^\s*[A-Za-z_~][A-Za-z0-9_<>\:\s\*&,\[\]]+\s+[A-Za-z_][A-Za-z0-9_]*\s*\([^;]*\)\s*(const)?\s*\{?\s*$)");
  if (std::regex_search(trimmed, kCStyle)) {
    const std::string lower = ToLower(trimmed);
    if (StartsWith(lower, "if ") || StartsWith(lower, "for ") || StartsWith(lower, "while ") ||
        StartsWith(lower, "switch ")) {
      return false;
    }
    return true;
  }
  return false;
}

int CountParameters(const std::string& line) {
  const auto left = line.find('(');
  const auto right = line.find(')', left == std::string::npos ? 0 : left + 1);
  if (left == std::string::npos || right == std::string::npos || right <= left + 1) {
    return 0;
  }
  int count = 1;
  int nested = 0;
  for (size_t i = left + 1; i < right; ++i) {
    if (line[i] == '(' || line[i] == '<' || line[i] == '[') {
      ++nested;
    } else if (line[i] == ')' || line[i] == '>' || line[i] == ']') {
      nested = std::max(0, nested - 1);
    } else if (line[i] == ',' && nested == 0) {
      ++count;
    }
  }
  return count;
}

std::string ExtractFunctionName(const std::string& line, const std::string& language) {
  std::smatch match;
  if (language == "Python") {
    static const std::regex pattern(R"(\bdef\s+([A-Za-z_][A-Za-z0-9_]*)\s*\()");
    if (std::regex_search(line, match, pattern)) {
      return match[1].str();
    }
  } else if (language == "Go") {
    static const std::regex pattern(R"(\bfunc\s+(?:\([^)]*\)\s*)?([A-Za-z_][A-Za-z0-9_]*)\s*\()");
    if (std::regex_search(line, match, pattern)) {
      return match[1].str();
    }
  } else if (language == "JavaScript" || language == "TypeScript") {
    static const std::regex func_pattern(R"(\bfunction\s+([A-Za-z_$][A-Za-z0-9_$]*)\s*\()");
    if (std::regex_search(line, match, func_pattern)) {
      return match[1].str();
    }
    static const std::regex arrow_pattern(R"(^\s*([A-Za-z_$][A-Za-z0-9_$]*)\s*=\s*\(?.*\)?\s*=>)");
    if (std::regex_search(line, match, arrow_pattern)) {
      return match[1].str();
    }
  } else {
    static const std::regex pattern(R"(([A-Za-z_][A-Za-z0-9_]*)\s*\()");
    std::string candidate;
    auto begin = std::sregex_iterator(line.begin(), line.end(), pattern);
    auto end = std::sregex_iterator();
    for (auto it = begin; it != end; ++it) {
      candidate = (*it)[1].str();
    }
    return candidate;
  }
  return "";
}

void AddFinding(std::vector<Finding>* findings,
                const SourceFile& source_file,
                int line,
                const std::string& rule_id,
                const std::string& severity,
                const std::string& message,
                const std::string& evidence,
                const std::string& suggestion) {
  if (findings->size() >= 80) {
    return;
  }
  Finding finding;
  finding.file = source_file.path.generic_string();
  finding.line = line;
  finding.language = source_file.language;
  finding.rule_id = rule_id;
  finding.severity = severity;
  finding.message = message;
  finding.evidence = evidence;
  finding.suggestion = suggestion;
  findings->push_back(std::move(finding));
}

std::string NormalizeLine(const std::string& line) {
  std::string normalized;
  normalized.reserve(line.size());
  bool last_space = false;
  for (char ch : line) {
    if (std::isspace(static_cast<unsigned char>(ch))) {
      if (!last_space) {
        normalized.push_back(' ');
      }
      last_space = true;
    } else {
      normalized.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
      last_space = false;
    }
  }
  return Trim(normalized);
}

}  // namespace

RuleEngine::RuleEngine(const AnalysisConfig& config) : config_(config), linter_runner_(config) {}

FileAnalysisResult RuleEngine::AnalyzeFile(const SourceFile& source_file) {
  FileAnalysisResult result;
  result.path = source_file.path;
  result.language = source_file.language;
  result.total_lines = static_cast<int>(source_file.lines.size());

  ParsedFeatures features;
  features.total_lines = static_cast<int>(source_file.lines.size());
  features.long_file = features.total_lines > 800;

  const bool enable_comment = config_.enabled_dimensions.count("comment") > 0;
  const bool enable_naming = config_.enabled_dimensions.count("naming") > 0;
  const bool enable_complexity = config_.enabled_dimensions.count("complexity") > 0;
  const bool enable_lint = config_.enabled_dimensions.count("lint") > 0;
  const bool enable_antipattern = config_.enabled_dimensions.count("antipattern") > 0;

  const CommentSyntax syntax = GetCommentSyntax(source_file.language);
  bool in_block_comment = false;
  int code_streak_without_comment = 0;
  int brace_depth = 0;
  int chain_length = 0;

  std::vector<int> function_lines;
  std::vector<bool> comment_flags(source_file.lines.size(), false);
  std::map<std::string, int> normalized_line_frequency;
  std::unordered_set<std::string> seen_identifiers;

  for (std::size_t i = 0; i < source_file.lines.size(); ++i) {
    const std::string& raw_line = source_file.lines[i];
    const std::string trimmed = Trim(raw_line);
    if (trimmed.empty()) {
      if (chain_length >= 4) {
        ++features.deep_condition_chain_count;
      }
      chain_length = 0;
      continue;
    }

    bool is_comment = false;
    if (in_block_comment) {
      is_comment = true;
      if (!syntax.block_end.empty() && raw_line.find(syntax.block_end) != std::string::npos) {
        in_block_comment = false;
      }
    } else {
      for (const auto& marker : syntax.single) {
        if (!marker.empty() && StartsWith(trimmed, marker)) {
          is_comment = true;
          break;
        }
      }
      if (!is_comment && !syntax.block_start.empty()) {
        const auto block_start_pos = raw_line.find(syntax.block_start);
        if (block_start_pos != std::string::npos) {
          is_comment = true;
          const auto block_end_pos = raw_line.find(syntax.block_end, block_start_pos + syntax.block_start.size());
          if (block_end_pos == std::string::npos && !syntax.block_end.empty()) {
            in_block_comment = true;
          }
        }
      }
    }

    if (is_comment) {
      comment_flags[i] = true;
      ++features.comment_lines;
      code_streak_without_comment = 0;
      const std::string lower = ToLower(trimmed);
      if (lower.find("todo") != std::string::npos || lower.find("fixme") != std::string::npos) {
        ++features.todo_count;
      }
      continue;
    }

    ++features.code_lines;
    ++code_streak_without_comment;
    if (code_streak_without_comment == 30) {
      ++features.long_no_comment_blocks;
    }

    const std::string normalized = NormalizeLine(trimmed);
    if (normalized.size() > 12) {
      ++normalized_line_frequency[normalized];
    }

    if (LooksLikeFunction(raw_line, source_file.language)) {
      ++features.function_count;
      function_lines.push_back(static_cast<int>(i));

      bool has_header = false;
      int lookback = 0;
      for (int j = static_cast<int>(i) - 1; j >= 0 && lookback < 3; --j) {
        const std::string previous = Trim(source_file.lines[static_cast<std::size_t>(j)]);
        if (previous.empty()) {
          continue;
        }
        ++lookback;
        if (comment_flags[static_cast<std::size_t>(j)]) {
          has_header = true;
        }
        break;
      }
      if (!has_header) {
        ++features.missing_header_count;
        if (enable_comment) {
          AddFinding(&result.findings, source_file, static_cast<int>(i) + 1, "comment.function_header", "warning",
                     "Function-like block is missing a nearby header comment.", trimmed,
                     "Add a short doc comment describing intent and side effects.");
        }
      }

      const int parameter_count = CountParameters(raw_line);
      if (parameter_count > 5) {
        ++features.long_param_count;
        if (enable_antipattern) {
          AddFinding(&result.findings, source_file, static_cast<int>(i) + 1, "antipattern.long_params", "warning",
                     "Function signature has too many parameters.", trimmed,
                     "Group related parameters into struct/object.");
        }
      }

      const std::string function_name = ExtractFunctionName(raw_line, source_file.language);
      if (source_file.language == "Python" && !function_name.empty() && !IsSnakeCase(function_name)) {
        ++features.python_non_snake_function_count;
        if (enable_naming) {
          AddFinding(&result.findings, source_file, static_cast<int>(i) + 1, "naming.python.snake_case", "warning",
                     "Python function name is not snake_case.", function_name,
                     "Rename function to snake_case.");
        }
      }
      if (source_file.language == "Go" && !function_name.empty() && function_name.find('_') != std::string::npos) {
        ++features.go_underscore_func_count;
        if (enable_naming) {
          AddFinding(&result.findings, source_file, static_cast<int>(i) + 1, "naming.go.underscore", "warning",
                     "Go function uses underscore naming.", function_name, "Prefer MixedCaps in Go identifiers.");
        }
      }
    }

    {
      static const std::regex class_pattern(R"(\bclass\s+([A-Za-z_][A-Za-z0-9_]*)\b)");
      std::smatch match;
      if ((source_file.language == "Java" || source_file.language == "C#") &&
          std::regex_search(raw_line, match, class_pattern)) {
        const std::string class_name = match[1].str();
        if (!IsPascalCase(class_name)) {
          ++features.java_csharp_bad_class_count;
          if (enable_naming) {
            AddFinding(&result.findings, source_file, static_cast<int>(i) + 1, "naming.class.pascal", "warning",
                       "Class name is not PascalCase.", class_name, "Rename class to PascalCase.");
          }
        }
      }
    }

    if ((source_file.language == "JavaScript" || source_file.language == "TypeScript") &&
        std::regex_search(raw_line, std::regex(R"(\bvar\s+[A-Za-z_$])"))) {
      ++features.js_var_count;
      if (enable_antipattern) {
        AddFinding(&result.findings, source_file, static_cast<int>(i) + 1, "antipattern.js.var", "warning",
                   "Legacy 'var' declaration detected.", trimmed, "Prefer const/let to avoid scope surprises.");
      }
    }

    if ((source_file.language == "C++" || source_file.language == "C/C++") &&
        ToLower(trimmed).find("using namespace std;") != std::string::npos) {
      ++features.using_namespace_std_count;
      if (enable_antipattern) {
        AddFinding(&result.findings, source_file, static_cast<int>(i) + 1, "antipattern.cpp.using_namespace_std",
                   "warning", "Global 'using namespace std;' found.", trimmed,
                   "Use explicit std:: qualifiers to reduce symbol collisions.");
      }
    }

    if (source_file.language == "MATLAB") {
      const std::string lower = ToLower(trimmed);
      if (lower.find("clear all") != std::string::npos || lower.find("clc") != std::string::npos) {
        ++features.matlab_workspace_wipe_count;
        if (enable_antipattern) {
          AddFinding(&result.findings, source_file, static_cast<int>(i) + 1, "antipattern.matlab.workspace_wipe",
                     "warning", "MATLAB workspace wipe command detected.", trimmed,
                     "Avoid clear-all style commands inside reusable scripts.");
        }
      }
    }

    {
      static const std::regex identifier_pattern(R"([A-Za-z_][A-Za-z0-9_]*)");
      auto begin = std::sregex_iterator(raw_line.begin(), raw_line.end(), identifier_pattern);
      auto end = std::sregex_iterator();
      for (auto it = begin; it != end; ++it) {
        const std::string token = it->str();
        if (IsKeyword(token)) {
          continue;
        }
        if (!seen_identifiers.insert(token).second) {
          continue;
        }
        ++features.identifier_total;
        ++features.style_counts[DetectNamingStyle(token)];

        const std::string lower = ToLower(token);
        if (lower == "tmp" || lower == "temp" || lower == "foo" || lower == "bar" || lower == "baz" ||
            lower == "aaa" || lower == "bbb" || lower == "var1" || lower == "data1" || lower == "test1") {
          ++features.bad_identifier_count;
          if (enable_naming) {
            AddFinding(&result.findings, source_file, static_cast<int>(i) + 1, "naming.low_semantic", "warning",
                       "Low semantic identifier name.", token, "Rename with intent-revealing wording.");
          }
        }

        if (token.size() <= 3 && lower != "idx" && lower != "len" && lower != "sum" && lower != "min" &&
            lower != "max" && lower != "i" && lower != "j" && lower != "k" && lower != "x" && lower != "y" &&
            lower != "z") {
          ++features.short_identifier_count;
        }
      }
    }

    {
      int opened = 0;
      int closed = 0;
      for (char ch : raw_line) {
        if (ch == '{') {
          ++opened;
        } else if (ch == '}') {
          ++closed;
        }
      }
      brace_depth += opened;
      brace_depth = std::max(0, brace_depth - closed);
      features.max_nesting = std::max(features.max_nesting, brace_depth);
    }

    if (source_file.language == "Python") {
      int leading_spaces = 0;
      while (leading_spaces < static_cast<int>(raw_line.size()) && raw_line[leading_spaces] == ' ') {
        ++leading_spaces;
      }
      features.max_nesting = std::max(features.max_nesting, leading_spaces / 4);
    }

    {
      static const std::regex if_pattern(R"(^\s*(if|else\s+if|elif)\b)");
      if (std::regex_search(raw_line, if_pattern)) {
        ++chain_length;
      } else {
        if (chain_length >= 4) {
          ++features.deep_condition_chain_count;
        }
        chain_length = 0;
      }
    }

    if (std::regex_search(raw_line, std::regex(R"(\b(catch|except)\b)"))) {
      const std::string lower = ToLower(raw_line);
      bool empty_handler = (lower.find("{}") != std::string::npos);
      if (!empty_handler) {
        for (std::size_t offset = 1; offset <= 2 && i + offset < source_file.lines.size(); ++offset) {
          const std::string next = Trim(source_file.lines[i + offset]);
          if (next.empty()) {
            continue;
          }
          const std::string next_lower = ToLower(next);
          if (next == "{}" || next == "{ }" || next_lower == "pass" || next == ";" || next_lower == "continue") {
            empty_handler = true;
          }
          break;
        }
      }
      if (empty_handler) {
        ++features.empty_handler_count;
        if (enable_antipattern) {
          AddFinding(&result.findings, source_file, static_cast<int>(i) + 1, "antipattern.empty_handler", "warning",
                     "Empty catch/except handler detected.", trimmed,
                     "Handle exception explicitly or log why it is ignored.");
        }
      }
    }

    {
      static const std::regex number_pattern(R"((^|[^A-Za-z_])(-?\d+(?:\.\d+)?))");
      auto begin = std::sregex_iterator(raw_line.begin(), raw_line.end(), number_pattern);
      auto end = std::sregex_iterator();
      for (auto it = begin; it != end; ++it) {
        const std::string value = (*it)[2].str();
        if (value == "0" || value == "1" || value == "-1") {
          continue;
        }
        ++features.magic_number_count;
      }
    }
  }

  if (chain_length >= 4) {
    ++features.deep_condition_chain_count;
  }

  for (std::size_t idx = 0; idx < function_lines.size(); ++idx) {
    const int start = function_lines[idx];
    const int end = (idx + 1 < function_lines.size()) ? function_lines[idx + 1] : features.total_lines;
    const int length = std::max(0, end - start);
    if (length > 60) {
      ++features.long_function_count;
      if (enable_complexity) {
        AddFinding(&result.findings, source_file, start + 1, "complexity.long_function", "warning",
                   "Function-like block exceeds 60 lines.", "length=" + std::to_string(length),
                   "Split into smaller units with clearer responsibilities.");
      }
    }
  }

  for (const auto& [normalized_line, frequency] : normalized_line_frequency) {
    if (frequency >= 4) {
      ++features.duplicate_groups;
      if (enable_complexity) {
        AddFinding(&result.findings, source_file, 0, "complexity.duplicate_snippet", "info",
                   "Repeated code snippet detected.", normalized_line,
                   "Consider extracting helper function/module.");
      }
    }
  }

  if (features.long_file && enable_complexity) {
    AddFinding(&result.findings, source_file, 0, "complexity.long_file", "warning",
               "File is very long (>800 lines).", "lines=" + std::to_string(features.total_lines),
               "Split into modules to reduce cognitive load.");
  }

  result.code_lines = features.code_lines;
  result.comment_lines = features.comment_lines;

  if (enable_comment) {
    const double comment_density = static_cast<double>(features.comment_lines) / std::max(1, features.code_lines);
    const double coverage_penalty = comment_density >= 0.15 ? 0.0 : ((0.15 - comment_density) / 0.15) * 40.0;
    const double missing_header_penalty =
        features.function_count == 0 ? 0.0
                                     : (static_cast<double>(features.missing_header_count) / features.function_count) *
                                           30.0;
    const double todo_density = static_cast<double>(features.todo_count) / std::max(1, features.code_lines);
    const double todo_penalty = Clamp(todo_density * 500.0, 0.0, 15.0);
    const double long_block_penalty = Clamp(features.long_no_comment_blocks * 5.0, 0.0, 15.0);
    result.dimension_scores.comment =
        Clamp(coverage_penalty + missing_header_penalty + todo_penalty + long_block_penalty, 0.0, 100.0);
  }

  if (enable_naming) {
    int dominant_style = 0;
    for (const auto& [_, count] : features.style_counts) {
      dominant_style = std::max(dominant_style, count);
    }
    const double inconsistency_penalty = features.identifier_total == 0
                                             ? 0.0
                                             : (1.0 - static_cast<double>(dominant_style) / features.identifier_total) *
                                                   40.0;
    const double bad_name_penalty = features.identifier_total == 0
                                        ? 0.0
                                        : (static_cast<double>(features.bad_identifier_count) / features.identifier_total) *
                                              35.0;
    const double short_name_penalty =
        features.identifier_total == 0
            ? 0.0
            : (static_cast<double>(features.short_identifier_count) / features.identifier_total) * 25.0;

    double expected_style_penalty = 0.0;
    std::string expected_style;
    auto override = config_.naming_style_overrides.find(ToLower(source_file.language));
    if (override != config_.naming_style_overrides.end()) {
      expected_style = override->second;
    } else if (source_file.language == "Python" || source_file.language == "Shell" || source_file.language == "MATLAB") {
      expected_style = "snake_case";
    } else if (source_file.language == "Java" || source_file.language == "C#") {
      expected_style = "camelCase";
    }
    if (!expected_style.empty() && features.identifier_total > 0) {
      const int expected_count = features.style_counts[expected_style];
      expected_style_penalty = (1.0 - static_cast<double>(expected_count) / features.identifier_total) * 15.0;
    }

    double core_extra_penalty = 0.0;
    core_extra_penalty += features.python_non_snake_function_count * 4.0;
    core_extra_penalty += features.java_csharp_bad_class_count * 4.0;
    core_extra_penalty += features.go_underscore_func_count * 4.0;

    result.dimension_scores.naming = Clamp(inconsistency_penalty + bad_name_penalty + short_name_penalty +
                                               expected_style_penalty + core_extra_penalty,
                                           0.0, 100.0);
  }

  if (enable_complexity) {
    const double long_function_penalty = Clamp(features.long_function_count * 12.0, 0.0, 35.0);
    const double nesting_penalty = features.max_nesting <= 4 ? 0.0 : Clamp((features.max_nesting - 4) * 6.0, 0.0, 25.0);
    const double long_file_penalty = features.long_file ? 15.0 : 0.0;
    const double duplicate_penalty = Clamp(features.duplicate_groups * 6.0, 0.0, 25.0);
    result.dimension_scores.complexity =
        Clamp(long_function_penalty + nesting_penalty + long_file_penalty + duplicate_penalty, 0.0, 100.0);
  }

  if (enable_antipattern) {
    const double magic_density = static_cast<double>(features.magic_number_count) / std::max(1, features.code_lines);
    const double magic_penalty = Clamp(magic_density * 220.0, 0.0, 40.0);
    const double long_param_penalty = Clamp(features.long_param_count * 10.0, 0.0, 30.0);
    const double chain_penalty = Clamp(features.deep_condition_chain_count * 12.0, 0.0, 20.0);
    const double empty_handler_penalty = Clamp(features.empty_handler_count * 18.0, 0.0, 30.0);
    const double core_extra_penalty = Clamp(features.using_namespace_std_count * 6.0 + features.js_var_count * 4.0 +
                                                features.matlab_workspace_wipe_count * 5.0,
                                            0.0, 20.0);
    result.dimension_scores.antipattern =
        Clamp(magic_penalty + long_param_penalty + chain_penalty + empty_handler_penalty + core_extra_penalty, 0.0, 100.0);
  }

  if (enable_lint) {
    LintResult lint = linter_runner_.Analyze(source_file);
    result.dimension_scores.lint = lint.smell_score;
    result.lint_degraded = lint.degraded;
    for (const auto& finding : lint.findings) {
      result.findings.push_back(finding);
    }
  }

  return result;
}

}  // namespace shitcheck
