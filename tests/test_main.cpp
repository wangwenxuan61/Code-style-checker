#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "shitcheck/config.h"
#include "shitcheck/language_detector.h"
#include "shitcheck/rule_engine.h"
#include "shitcheck/score_engine.h"

namespace {

void Require(bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

void TestLanguageDetector() {
  Require(shitcheck::LanguageDetector::Detect("demo.py", "") == "Python", "Expected .py => Python");
  Require(shitcheck::LanguageDetector::Detect("main.cpp", "") == "C++", "Expected .cpp => C++");
  Require(shitcheck::LanguageDetector::Detect("Makefile", "") == "Makefile", "Expected Makefile special case");
  Require(shitcheck::LanguageDetector::Detect("runner", "#!/usr/bin/env python3") == "Python",
          "Expected shebang python detection");
  Require(shitcheck::LanguageDetector::Detect("plain.unknownext", "") == "Unknown", "Unknown extension fallback failed");
}

void TestGradeBoundaries() {
  Require(shitcheck::ScoreEngine::GradeFromScore(0) == "A", "Grade A lower bound failed");
  Require(shitcheck::ScoreEngine::GradeFromScore(39) == "B", "Grade B upper bound failed");
  Require(shitcheck::ScoreEngine::GradeFromScore(59.1) == "D", "Grade threshold split failed");
  Require(shitcheck::ScoreEngine::GradeRank("A") < shitcheck::ScoreEngine::GradeRank("E"),
          "Grade rank ordering failed");
}

void TestRuleEngineBasicSignals() {
  shitcheck::AnalysisConfig config = shitcheck::ConfigLoader::Default();
  config.external_linters.enabled = false;

  shitcheck::SourceFile source_file;
  source_file.path = std::filesystem::path("sample.py");
  source_file.language = "Python";
  source_file.lines = {
      "def DoWork(a,b,c,d,e,f):",
      "    tmp = 42",
      "    foo = 777",
      "    if a > 10:",
      "        if b > 20:",
      "            if c > 30:",
      "                if d > 40:",
      "                    return foo",
      "",
      "def xY():",
      "    pass",
  };

  shitcheck::RuleEngine engine(config);
  const shitcheck::FileAnalysisResult result = engine.AnalyzeFile(source_file);

  Require(result.dimension_scores.comment > 20.0, "Comment score should be elevated for undocumented file");
  Require(result.dimension_scores.naming > 10.0, "Naming score should detect low-quality identifiers");
  Require(result.dimension_scores.antipattern > 10.0, "Antipattern score should detect long params/magic numbers");
  Require(!result.findings.empty(), "Expected at least one finding");
}

void TestProjectAggregation() {
  shitcheck::AnalysisConfig config = shitcheck::ConfigLoader::Default();
  config.external_linters.enabled = false;

  shitcheck::FileAnalysisResult file_a;
  file_a.language = "Python";
  file_a.dimension_scores.comment = 40;
  file_a.dimension_scores.naming = 50;
  file_a.dimension_scores.complexity = 20;
  file_a.dimension_scores.lint = 0;
  file_a.dimension_scores.antipattern = 20;

  shitcheck::FileAnalysisResult file_b;
  file_b.language = "C++";
  file_b.dimension_scores.comment = 20;
  file_b.dimension_scores.naming = 30;
  file_b.dimension_scores.complexity = 40;
  file_b.dimension_scores.lint = 0;
  file_b.dimension_scores.antipattern = 10;

  const std::vector<shitcheck::FileAnalysisResult> files = {file_a, file_b};
  const shitcheck::ProjectReport report =
      shitcheck::ScoreEngine::BuildProjectReport(files, config, std::filesystem::path("."));

  Require(report.files_scanned == 2, "Project file count mismatch");
  Require(report.languages.size() == 2, "Project language count mismatch");
  Require(report.smell_score >= 0.0 && report.smell_score <= 100.0, "Smell score out of range");
}

}  // namespace

int main() {
  try {
    TestLanguageDetector();
    TestGradeBoundaries();
    TestRuleEngineBasicSignals();
    TestProjectAggregation();
    std::cout << "All tests passed.\n";
    return 0;
  } catch (const std::exception& ex) {
    std::cerr << "Test failure: " << ex.what() << "\n";
    return 1;
  }
}
