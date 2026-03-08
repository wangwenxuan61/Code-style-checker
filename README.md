# shitcheck

一个多语言“屎山体检器”。  
它会扫描你的项目，评估注释、命名、复杂度、反模式等，最后给出一个直观的“屎气指数”。

如果代码很干净：夸你。  
如果代码很上头：它会很诚实地告诉你哪里在发酵。

## 普通用户：下载就能跑（不需要 C++ 环境）

1. 到 GitHub Releases 下载 `shitcheck-windows-x64.zip`
2. 解压
3. 双击 `run_shitcheck.bat`
4. 在弹窗里选你要扫描的项目目录
5. 扫描完成后会生成两份报告：
   - `<你的项目>\shitcheck-report.md`（推荐看这个，包含全部问题）
   - `<你的项目>\shitcheck-report.json`（方便机器处理/接 CI）

提示：如果你只下载了源码而不是 Release 压缩包，那还是要先编译。

## 开发者：从源码构建

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## 命令行速查

```powershell
.\build\Release\shitcheck.exe list-languages
.\build\Release\shitcheck.exe scan <path> --config .shitcheck.yml --json out\report.json --md out\report.md --min-grade C
.\build\Release\shitcheck.exe interactive
.\build\Release\shitcheck.exe
```

- 不带参数直接运行：进入交互模式。
- `--md`：输出 Markdown 报告（默认写到项目目录 `shitcheck-report.md`）。
- `--json`：输出 JSON 报告（默认写到项目目录 `shitcheck-report.json`）。
- `--min-grade`：设置最低等级门禁，不达标退出码为 `2`（可用于 CI 卡 PR）。

## 报告怎么读

- 总分 `smell_score` 范围 `0-100`，分数越高越“有味道”。
- 等级区间：
  - `A`：0-19
  - `B`：20-39
  - `C`：40-59
  - `D`：60-79
  - `E`：80-100
- 每个分项（注释/命名/复杂度/Lint/反模式）满分都是 `100`。
- 总分满分也是 `100`，按权重加权计算：
  - `总分 = Σ(分项分 × 权重) / 权重总和`
- Markdown 报告会写清楚：
  - 每个分项的分数
  - 权重
  - 对总分贡献
  - 为什么是这个分（命中的主要规则）
  - 全量问题列表（不是只显示前几条）

## 配置

可选配置文件：`.shitcheck.yml`  
示例见 [`.shitcheck.yml.example`](./.shitcheck.yml.example)。
