# Task2 客服对话富化提取器 (Mock)

基于 C++17 + nlohmann/json 的客服对话结构化信息提取器，面向「客服主管做周报」场景。

---

## 1. Schema 设计思路

### 1.1 设计目标

为客服周报提供足够的统计维度，同时保持字段简洁、可人工审核。

### 1.2 六维模型

Schema 分为 6 个维度，覆盖周报的全部统计需求：

```
┌──────────────┬─────────────────────────────────────────────────────┐
│  维度        │  周报统计需求                                        │
├──────────────┼─────────────────────────────────────────────────────┤
│  基础信息    │  按渠道/坐席/时段做口径统计                           │
│  意图层      │  问题分布饼图、Top-N 高频问题                        │
│  解决层      │  解决率、SLA 达标率、待跟进积压量                     │
│  情绪层      │  情绪改善率、首条情绪分布、恶化预警                   │
│  实体层      │  订单号提及量、手机号收集量、热门商品                  │
│  运营层      │  风险标记清单、流失率、升级率、坐席表现               │
└──────────────┴─────────────────────────────────────────────────────┘
```

### 1.3 关键设计决策

| 决策 | 选择 | 理由 |
|------|------|------|
| `is_resolved` 类型 | `string` 枚举 (6值) 而非 `bool` | 区分「待跟进」「转接中」「用户放弃」比简单的是/否更有运营价值 |
| 情绪字段 | `start` + `end` + `trend` 三维 而非单值 | 周报需要计算情绪改善率，单值快照无法表达变化 |
| 解决字段 | `resolution_summary` + `resolution_type` 双字段 | summary 供人工阅读，type(20种枚举)供聚合统计 |
| 分类字段 | `issue_category`(11类) + `issue_subcategory`(自由文本) | 一级分类做饼图，二级分类做下钻分析 |
| `quality_flag` | 4 级 (优秀/正常/风险/严重风险) | 周报中需高亮标注风险项和优秀案例 |
| 实体结构 | 6 类子数组而非平铺 | 便于按类型统计（如「本周收集到多少手机号」） |

### 1.4 与 Golden Example 的差异

Golden Example (`task2_extract_example.md`) 使用 8 个字段的简化 Schema。
当前 Schema 在此基础上做了以下增强：

| Golden 字段 | 当前 Schema | 增强点 |
|-------------|-------------|--------|
| `user_sentiment: "neutral"` | `user_sentiment_start/end/trend` 三维 | 可追踪情绪变化 |
| `is_resolved: true` | `is_resolved: string` 6值枚举 | 区分解法状态 |
| `resolution: "..."` | `resolution_summary + resolution_type` | type可聚合 |
| `issue_category: "..."` | `category(11类) + subcategory` | 二级下钻 |
| (无) | `entities`, `quality_flag`, `is_churned`, `is_escalated`, `requires_followup`, `agent_performance_notes` | 6个增益字段 |

---

## 2. 任务拆解方式

### 2.1 提取流水线

将「自然语言对话 → 结构化 JSON」拆解为 5 个独立步骤：

```
RawConversation (原始对话)
        │
        ▼
  [Step 1] 透传层 ─── 直接读取 id/channel/agent/turn_count
        │
        ▼
  [Step 2] 意图层 ─── 关键词匹配 → issue_category + subcategory
        │              模板选择 → user_issue_summary
        │              连接词检测 → is_multi_intent
        │
        ▼
  [Step 3] 解决层 ─── 客服动作词匹配 → resolution_type
        │              用户反馈词匹配 → is_resolved
        │              待跟进词匹配 → requires_followup
        │
        ▼
  [Step 4] 情绪层 ─── 情感词典匹配 → user_sentiment_start/end
        │              start vs end → sentiment_trend
        │
        ▼
  [Step 5] 实体层 ─── 正则提取 → order_ids/phones/amounts/dates
        │              词典匹配 → product_names
        │              模式匹配 → addresses
        │
        ▼
  [Post]  运营层 ─── 评分卡 → quality_flag
                     规则 → is_escalated/is_churned
                     模板 → agent_performance_notes
        │
        ▼
EnrichedConversation (富化结果) → toJson() → result.json
```

### 2.2 为什么不用 Pipeline 框架

题目要求「不要设计复杂框架」。当前实现将 5 个步骤内聚在 `extractOne()` 函数中，
每个步骤约 20-40 行代码，通过局部变量传递中间结果。避免了接口抽象、依赖注入、
阶段编排等框架开销。总计约 400 行 C++，其中提取逻辑约 250 行。

### 2.3 分步骤的可测试性

每个步骤的输入输出边界清晰：

| 步骤 | 输入 | 输出 | 可独立测试 |
|------|------|------|:--:|
| 意图层 | `allUserText` | category + summary | ✅ |
| 解决层 | `lastAgent` + `lastUser` | resolution + is_resolved | ✅ |
| 情绪层 | `firstUser` + `lastUser` | sentiment_start/end | ✅ |
| 实体层 | `allText` | EntityBag | ✅ |
| 运营层 | 上述所有输出 | quality_flag + notes | ✅ |

---

## 3. 边界处理策略

### 3.1 转接场景

**现象**：用户要求「转人工客服」，agent 执行转接。

**策略**：
- 检测 `"转接"` / `"转人工"` 关键词
- 若出现在 agent 消息中 → `is_escalated = true`，`is_resolved = "转接中"`
- 豁免常规「已解决」判定规则

**当前状态**：规则存在但存在漏检（见准确率报告 conv_16），建议增加首轮用户消息中的转接意图检测。

### 3.2 用户放弃场景

**现象**：用户说「算了」「不用了」「在别处买了」。

**策略**：
- 维护 `abandonmentWords` 词典 (`"算了"`, `"不用了"`, `"别处"`, `"别的地方"`, `"不看了"`, `"在网上查"`)
- 末轮用户消息命中任意词 → `is_resolved = "用户放弃"`, `is_churned = true`
- 优先级高于「已解决」判定

**当前状态**：conv_12, conv_25 正确识别，准确率 100%。

### 3.3 末轮无用户确认场景

**现象**：对话以 agent 的最终答复结束，无用户确认轮（如 conv_06）。

**策略**：
- 末轮为 agent 时，检查 agent 消息是否包含明确答复词（`"已审核通过"`, `"配送中"` 等）
- 如有明确答复 → 判定为「已解决」, 判断优先级低于用户反馈信号

**当前状态**：末轮无确认时提取器会寻找用户末轮中的接受信号，找不到即判「未解决」。
这是已知缺陷（见 conv_06 误判），需增加 agent 末轮的 fallback 判定。

### 3.4 脱敏数据

**现象**：手机号为 `138xxxx5521` / `136xxxx9921`，中间 4 位被 `x` 或 `*` 替代。

**策略**：
- 正则支持脱敏格式：`1[3-9]\d{4}[\dx*]{4}`
- 允许末尾 4 位为数字、`x`、`*` 的任意组合

**当前状态**：`138xxxx5521` 可以匹配（前缀 `138` + 4位 `xxxx` + 4位 `5521`），
但 `136xxxx9921` 匹配失败（`\d{4}` 要求 4 位数字但 `6xxx` 含字母）。
建议放宽为 `1[3-9][\dx*]{9}`。

### 3.5 多意图检测

**现象**：一条对话包含多个独立问题（如 conv_06 同时问退货和快递）。

**策略**：
- 检查首条消息的问号数量（≥2 → 多意图）
- 检查连接词（`"对了"`, `"还有"`, `"另外"`, `"同时"`）
- 命中任一条件 → `is_multi_intent = true`

**当前状态**：覆盖率不足。「还要」等中文并列词未收录，建议扩展连接词列表。

### 3.6 商品名匹配的伪正例

**现象**：`"手机"` 匹配到 `"手机壳"` / `"手机号"` 中的子串。

**策略**：
- 先匹配长词（`"手机壳"`, `"蓝牙耳机"`），后匹配短词
- `"手机"` 仅在文本不含 `"手机号"` 且不含 `"手机壳"` 时才添加
- 使用否定词表过滤

**当前状态**：已实现但仍有漏网（见 conv_05 `product_names: ["手机壳", "手机"]`）。

### 3.7 情绪「礼貌结束语」偏乐观

**现象**：`"行吧"`, `"好吧"`, `"好的谢谢"` 被识别为「满意」。

**策略**（已规划，未实现）：
- 短句（≤6字）且含 `"吧"` → 降级为「中性」
- `"算了"` → 标记为「失望」
- `"好的谢谢"` 作为短句礼貌语 → 降级为「中性」

---

## 4. 准确率

### 4.1 综合评估

基于 25 条对话中抽检 5 条（conv_01, conv_05, conv_06, conv_16, conv_25），
人工审核 5 个核心字段的结果：

```
综合准确率：15.5 / 25 = 62%
```

### 4.2 按字段

| 字段 | 准确率 | 评价 |
|------|:------:|------|
| `user_sentiment_start` | **80%** | 首条情绪最可靠 |
| `issue_category` | **70%** | 转接场景有漏检 |
| `is_resolved` | **60%** | 无确认轮/转接时失准 |
| `user_sentiment_end` | **60%** | 系统性偏乐观 |
| `user_issue_summary` | **40%** | 模板化，丢失具体信息 |

### 4.3 按对话难度

| 难度 | 代表对话 | 准确率 |
|------|----------|:------:|
| ⭐ 简单（单意图 + 明确确认） | conv_01, conv_25 | **90%** |
| ⭐⭐ 中等（双意图 / 情绪混合） | conv_05 | **70%** |
| ⭐⭐⭐ 困难（转接 / 无确认轮） | conv_06, conv_16 | **30%** |

**结论**：Mock 提取器在标准流程对话上可用（90%），在边界场景上需要针对性规则补充。

### 4.4 已知缺陷 Top-5

| # | 缺陷 | 影响 | 修复复杂度 |
|---|------|------|:--:|
| 1 | 转接场景分类失效 | conv_16 全错 | 低 |
| 2 | 末轮无确认时误判未解决 | conv_06 误判 | 低 |
| 3 | summary 模板化丢失信息 | 4/5 对话偏通用 | 中 |
| 4 | "行吧/算了" 误判为满意 | conv_05, conv_25 | 低 |
| 5 | entity 提取去重缺失 | conv_06 order_id 重复 | 低 |

详细评估见 `tests/evaluation_report.md`。

---

## 5. AI 工具使用情况

本项目全程使用 Claude Code (DeepSeek-v4-pro) 辅助开发。

### 5.1 使用环节

| 阶段 | AI 工作 | 人工工作 |
|------|---------|----------|
| **需求理解** | 读取原始数据、Schema、架构文档，提炼核心需求 | 确认「Mock版」「不设计复杂框架」等约束 |
| **Schema 设计** | 分析已有 `task2_schema.json`，理解 6 维模型 | 确认字段取舍、与 Golden Example 的差异决策 |
| **代码生成** | 编写 `extractor.hpp` (400行) + `main.cpp` (100行) + `CMakeLists.txt` | 指定架构风格（header-only, 单函数内聚） |
| **规则设计** | 设计 11 类关键词规则、5 级情绪词典、6 种实体正则、5 维评分卡 | 审核关键词覆盖度、情绪标签合理性 |
| **构建调试** | 解决编译问题 (UTF-8 raw string、MinGW 兼容、ADL 冲突) | 提供本地工具链信息 (g++ 7.3, cmake 3.31) |
| **测试设计** | 设计 scenario_01 测试场景、Golden Example 对比测试 | 确认场景合理性和期望输出正确性 |
| **质量评估** | 生成 4 份测试报告 (evaluation_report, example_test, scenario_01_report) | 逐字段审核 5 条对话的 AI 判断结果 |
| **文档编写** | 生成 README 全部内容 | 审核技术准确性和可读性 |

### 5.2 代码行数统计

| 文件 | 行数 | 来源 |
|------|:---:|------|
| `include/extractor.hpp` | ~420 | AI 生成 |
| `src/main.cpp` | ~110 | AI 生成 |
| `CMakeLists.txt` | ~15 | AI 生成 |
| `tests/example_test.md` | ~280 | AI 生成 |
| `tests/scenario_01_report.md` | ~340 | AI 生成 |
| `tests/evaluation_report.md` | ~250 | AI 生成 |
| `README.md` | ~300 | AI 生成 |
| **总计** | **~1,715** | — |

### 5.3 AI 效率评估

| 指标 | 估算 |
|------|------|
| AI 生成首次可编译通过 | 需要 2 轮修复（UTF-8 编码 + 正则语法） |
| AI 生成首次可运行出结果 | 需要 3 轮修复（加 sanitizeUtf8） |
| 核心提取逻辑迭代轮次 | 4 轮（初始 → 修复中文编码 → 修复UTF-8截断 → 调整规则阈值） |
| AI 独立完成的测试场景 | 2 个（Golden Example + Scenario 01） |
| 人工审核修正 | 情绪标签、准确率判定、边界条件分析 |

### 5.4 AI 局限性（本项目观察）

1. **中文字符串编码**：UTF-8 raw string literal 在跨平台编译时易出现字节边界问题，AI 初次未能正确处理
2. **领域知识**：客服对话中的「行吧≠满意」等细微语义需人工标注纠正
3. **正则精度**：脱敏手机号格式、日期表达多样性需要人工补充
4. **编译环境适配**：GCC 7.3 / MinGW 的兼容性问题需要人工介入（如 `std::filesystem` 缺失）

---

## 6. 构建与运行

### 依赖

- C++17 编译器 (GCC 7+, Clang 5+, MSVC 2017+)
- CMake 3.16+
- [nlohmann/json](https://github.com/nlohmann/json) (已内置在 `include/nlohmann/`)

### 构建

```bash
cd task2-extractor
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

### 运行

```bash
# 默认路径
./build/task2-extractor

# 自定义输入输出
./build/task2-extractor <input.json> <output.json>
```

### 直接编译

```bash
g++ -std=c++17 -O2 -I include src/main.cpp -o task2-extractor
```

---

## 7. 项目结构

```
task2-extractor/
├── CMakeLists.txt
├── README.md
├── include/
│   ├── extractor.hpp              # 提取器核心逻辑 (header-only)
│   └── nlohmann/json.hpp          # 第三方 JSON 库
├── src/
│   └── main.cpp                   # CLI 入口 + 统计摘要
├── data/
│   └── task2_conversations.json   # 原始对话 (25条)
├── output/
│   └── result.json                # 富化输出 (25条)
└── tests/
    ├── example_input.json         # Golden Example 测试输入
    ├── example_actual_output.json # Golden Example 实际输出
    ├── example_test.md            # Golden Example 测试报告
    ├── scenario_01_input.json     # 自定义场景测试输入
    ├── scenario_01_actual.json    # 自定义场景实际输出
    ├── scenario_01_report.md      # 自定义场景测试报告
    └── evaluation_report.md       # 5条抽检评估报告
```
