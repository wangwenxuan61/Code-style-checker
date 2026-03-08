#ifndef SHITCHECK_RULE_ENGINE_H
#define SHITCHECK_RULE_ENGINE_H

#include "shitcheck/external_linter.h"
#include "shitcheck/models.h"

namespace shitcheck {

class RuleEngine {
 public:
  explicit RuleEngine(const AnalysisConfig& config);
  FileAnalysisResult AnalyzeFile(const SourceFile& source_file);

 private:
  AnalysisConfig config_;
  ExternalLinterRunner linter_runner_;
};

}  // namespace shitcheck

#endif
