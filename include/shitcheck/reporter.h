#ifndef SHITCHECK_REPORTER_H
#define SHITCHECK_REPORTER_H

#include <filesystem>
#include <string>

#include "shitcheck/models.h"

namespace shitcheck {

class Reporter {
 public:
  static void PrintSummary(const ProjectReport& report);
  static std::string ToJson(const ProjectReport& report);
  static std::string ToMarkdown(const ProjectReport& report);
  static bool WriteJson(const ProjectReport& report, const std::filesystem::path& output_path);
  static bool WriteMarkdown(const ProjectReport& report, const std::filesystem::path& output_path);
};

}  // namespace shitcheck

#endif
