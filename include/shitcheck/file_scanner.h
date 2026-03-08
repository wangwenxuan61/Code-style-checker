#ifndef SHITCHECK_FILE_SCANNER_H
#define SHITCHECK_FILE_SCANNER_H

#include <filesystem>
#include <string>
#include <vector>

#include "shitcheck/models.h"

namespace shitcheck {

class FileScanner {
 public:
  explicit FileScanner(const AnalysisConfig& config);
  std::vector<SourceFile> Scan(const std::filesystem::path& root) const;

 private:
  bool ShouldSkipDirectory(const std::filesystem::path& directory_path) const;
  bool ShouldIncludeFile(const std::filesystem::path& relative_path) const;
  bool IsBinaryFile(const std::filesystem::path& file_path) const;
  std::vector<std::string> ReadLines(const std::filesystem::path& file_path) const;

  AnalysisConfig config_;
};

}  // namespace shitcheck

#endif
