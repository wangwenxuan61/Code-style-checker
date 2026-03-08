#include "shitcheck/language_detector.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <unordered_set>

namespace shitcheck {

namespace {

std::string ToLower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return value;
}

const std::unordered_map<std::string, std::string> kExtensionToLanguage = {
    {".c", "C"},           {".h", "C/C++"},      {".cc", "C++"},       {".cpp", "C++"},
    {".cxx", "C++"},       {".hh", "C++"},       {".hpp", "C++"},      {".hxx", "C++"},
    {".m", "MATLAB"},      {".py", "Python"},    {".pyw", "Python"},   {".java", "Java"},
    {".cs", "C#"},         {".go", "Go"},        {".js", "JavaScript"},{".mjs", "JavaScript"},
    {".cjs", "JavaScript"},{".jsx", "JavaScript"},{".ts", "TypeScript"},{".tsx", "TypeScript"},
    {".sh", "Shell"},      {".bash", "Shell"},   {".zsh", "Shell"},    {".ps1", "PowerShell"},
    {".rb", "Ruby"},       {".php", "PHP"},      {".rs", "Rust"},      {".kt", "Kotlin"},
    {".kts", "Kotlin"},    {".swift", "Swift"},  {".scala", "Scala"},  {".dart", "Dart"},
    {".lua", "Lua"},       {".pl", "Perl"},      {".r", "R"},          {".sql", "SQL"},
    {".yaml", "YAML"},     {".yml", "YAML"},     {".json", "JSON"},    {".toml", "TOML"},
    {".xml", "XML"},       {".html", "HTML"},    {".htm", "HTML"},     {".css", "CSS"},
    {".scss", "SCSS"},     {".less", "Less"},    {".proto", "Proto"},  {".groovy", "Groovy"},
    {".vb", "VisualBasic"},{".fs", "F#"},        {".clj", "Clojure"},  {".elm", "Elm"},
    {".hs", "Haskell"},    {".ml", "OCaml"},     {".mli", "OCaml"},    {".nim", "Nim"},
    {".zig", "Zig"},       {".sol", "Solidity"}, {".jl", "Julia"},     {".tex", "TeX"},
    {".vue", "Vue"},       {".svelte", "Svelte"},{".cmake", "CMake"},  {".ini", "INI"},
    {".cfg", "Config"},    {".conf", "Config"},  {".md", "Markdown"},
};

const std::unordered_map<std::string, std::string> kSpecialFiles = {
    {"makefile", "Makefile"},
    {"cmakelists.txt", "CMake"},
    {"dockerfile", "Dockerfile"},
    {"rakefile", "Ruby"},
    {"gemfile", "Ruby"},
    {"pom.xml", "XML"},
};

const std::unordered_set<std::string> kCoreLanguages = {
    "C", "C++", "C/C++", "Python", "Java", "C#", "JavaScript", "TypeScript", "Go", "MATLAB", "Shell"};

}  // namespace

std::string LanguageDetector::Detect(const std::filesystem::path& file_path, const std::string& first_line) {
  const std::string extension = ToLower(file_path.extension().string());
  auto extension_match = kExtensionToLanguage.find(extension);
  if (extension_match != kExtensionToLanguage.end()) {
    return extension_match->second;
  }

  const std::string filename = ToLower(file_path.filename().string());
  auto special_match = kSpecialFiles.find(filename);
  if (special_match != kSpecialFiles.end()) {
    return special_match->second;
  }

  const std::string shebang = ToLower(first_line);
  if (shebang.rfind("#!", 0) == 0) {
    if (shebang.find("python") != std::string::npos) {
      return "Python";
    }
    if (shebang.find("node") != std::string::npos) {
      return "JavaScript";
    }
    if (shebang.find("bash") != std::string::npos || shebang.find("/sh") != std::string::npos ||
        shebang.find("zsh") != std::string::npos) {
      return "Shell";
    }
    if (shebang.find("ruby") != std::string::npos) {
      return "Ruby";
    }
    if (shebang.find("perl") != std::string::npos) {
      return "Perl";
    }
    if (shebang.find("php") != std::string::npos) {
      return "PHP";
    }
  }

  return "Unknown";
}

std::vector<std::string> LanguageDetector::SupportedLanguages() {
  std::set<std::string> unique;
  for (const auto& [_, language] : kExtensionToLanguage) {
    unique.insert(language);
  }
  for (const auto& [_, language] : kSpecialFiles) {
    unique.insert(language);
  }
  return std::vector<std::string>(unique.begin(), unique.end());
}

bool LanguageDetector::IsCoreLanguage(const std::string& language) {
  return kCoreLanguages.find(language) != kCoreLanguages.end();
}

const std::unordered_map<std::string, std::string>& LanguageDetector::ExtensionMap() {
  return kExtensionToLanguage;
}

}  // namespace shitcheck
