#ifndef SHITCHECK_EXTERNAL_LINTER_H
#define SHITCHECK_EXTERNAL_LINTER_H

#include <map>
#include <string>
#include <vector>

#include "shitcheck/models.h"

namespace shitcheck {

struct LintResult {
  double smell_score = 0.0;
  bool degraded = false;
  std::vector<Finding> findings;
};

class ExternalLinterRunner {
 public:
  explicit ExternalLinterRunner(const AnalysisConfig& config);
  LintResult Analyze(const SourceFile& source_file);

 private:
  std::string ResolveTemplate(const std::string& language) const;
  std::string SubstituteFile(const std::string& command_template, const std::string& file_path) const;
  std::pair<int, std::string> RunCommand(const std::string& command) const;
  bool LooksLikeMissingTool(const std::string& output) const;
  double ParseSmellScore(const std::string& output, std::vector<Finding>* findings, const SourceFile& source_file) const;

  AnalysisConfig config_;
  std::map<std::string, std::string> default_templates_;
};

}  // namespace shitcheck

#endif
