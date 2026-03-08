#ifndef SHITCHECK_SCORE_ENGINE_H
#define SHITCHECK_SCORE_ENGINE_H

#include <filesystem>
#include <vector>

#include "shitcheck/models.h"

namespace shitcheck {

class ScoreEngine {
 public:
  static ProjectReport BuildProjectReport(const std::vector<FileAnalysisResult>& file_results,
                                          const AnalysisConfig& config,
                                          const std::filesystem::path& project_root);
  static std::string GradeFromScore(double smell_score);
  static int GradeRank(const std::string& grade);
  static std::string FunLabelFromGrade(const std::string& grade);
};

}  // namespace shitcheck

#endif
