#ifndef SHITCHECK_CONFIG_H
#define SHITCHECK_CONFIG_H

#include <filesystem>

#include "shitcheck/models.h"

namespace shitcheck {

class ConfigLoader {
 public:
  static AnalysisConfig Default();
  static AnalysisConfig Load(const std::filesystem::path& config_path);
};

}  // namespace shitcheck

#endif
