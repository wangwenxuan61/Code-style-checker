#ifndef SHITCHECK_LANGUAGE_DETECTOR_H
#define SHITCHECK_LANGUAGE_DETECTOR_H

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace shitcheck {

class LanguageDetector {
 public:
  static std::string Detect(const std::filesystem::path& file_path, const std::string& first_line = "");
  static std::vector<std::string> SupportedLanguages();
  static bool IsCoreLanguage(const std::string& language);
  static const std::unordered_map<std::string, std::string>& ExtensionMap();
};

}  // namespace shitcheck

#endif
