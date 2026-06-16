# Golden Example 测试报告

> **测试目标**：将 `task2_extract_example.md` 中的 `conv_example_01` 作为标准测试样例
> (Golden Example)，评估当前 Mock 提取器的输出质量。
>
> **方法**：将示例对话构造为 JSON 输入，经 Mock 提取器处理后，逐字段与期望输出对比。
> **原则**：仅测试与评审，不修改业务代码。

---

## 一、输入数据

文件：`tests/example_input.json`

```json
[
  {
    "id": "conv_example_01",
    "channel": "在线",
    "agent": "小王",
    "turns": [
      {"role": "user",   "content": "我买的手机壳收到是碎的，要退款"},
      {"role": "agent",  "content": "抱歉，请拍照发给我看一下"},
      {"role": "user",   "content": "[已发送图片]"},
      {"role": "agent",  "content": "确认是破损的，我帮您申请退款，退回运费我们承担"},
      {"role": "user",   "content": "好的谢谢"}
    ]
  }
]
```

---

## 二、期望输出 (Golden)

```json
{
  "conversation_id":    "conv_example_01",
  "user_issue_summary": "收到商品破损，要求退款",
  "issue_category":     "商品质量问题",
  "resolution":         "退款处理，运费商家承担",
  "is_resolved":        true,
  "turn_count":         5,
  "user_sentiment":     "neutral",
  "channel":            "在线"
}
```

---

## 三、实际输出 (Mock Extractor)

```json
{
  "conversation_id":     "conv_example_01",
  "channel":             "在线",
  "agent":               "小王",
  "turn_count":          5,
  "issue_category":      "退货退款",
  "issue_subcategory":   "质量问题退款",
  "user_issue_summary":  "用户发起退货退款请求",
  "resolution_summary":  "确认是破损的，我帮您申请退款，退回运费我们承担",
  "resolution_type":     "退款+补偿",
  "is_resolved":         "已解决",
  "user_sentiment_start":"中性",
  "user_sentiment_end":  "满意",
  "sentiment_trend":     "改善",
  "is_multi_intent":     false,
  "is_escalated":        false,
  "is_churned":          false,
  "quality_flag":        "优秀",
  "requires_followup":   false,
  "agent_performance_notes": "服务专业，解决问题高效",
  "entities": {
    "order_ids":     [],
    "phone_numbers": [],
    "product_names": ["手机壳", "手机"],
    "addresses":     [],
    "amounts":       [],
    "dates":         []
  }
}
```

---

## 四、逐字段对比

| # | 黄金字段 | 期望值 | 实际值 | 结果 |
|---|----------|--------|--------|------|
| 1 | `conversation_id` | `"conv_example_01"` | `"conv_example_01"` | ✅ 一致 |
| 2 | `channel` | `"在线"` | `"在线"` | ✅ 一致 |
| 3 | `turn_count` | `5` | `5` | ✅ 一致 |
| 4 | `user_issue_summary` | `"收到商品破损，要求退款"` | `"用户发起退货退款请求"` | ❌ 不匹配 |
| 5 | `issue_category` | `"商品质量问题"` | `"退货退款"` | ❌ 不匹配 |
| 6 | `resolution` | `"退款处理，运费商家承担"` | (见下方分析) | ⚠️ 字段结构不同 |
| 7 | `is_resolved` | `true` | `"已解决"` | ⚠️ 类型不同 |
| 8 | `user_sentiment` | `"neutral"` | (见下方分析) | ⚠️ 字段结构不同 |

---

## 五、差异详细分析

### 差异分为两类：**A) Schema 设计差异**（有意为之，更丰富）与 **B) 提取逻辑缺陷**（需改进）。

---

### 类别 A：Schema 设计差异（高保真度 vs 简洁性）

#### A1. `is_resolved` — bool vs string enum

| | |
|---|---|
| **期望** | `true` (bool) |
| **实际** | `"已解决"` (string) |

**分析**：示例使用布尔值仅表示「是/否」，当前 Schema 使用 6 值枚举
（已解决/部分解决/未解决/转接中/用户放弃/待跟进）。
对于客服周报场景，6 值枚举能区分"待跟进"与"未解决"，比布尔值更有运营价值。

**评级**：✅ 当前设计更优（更细粒度，满足周报中对「待跟进率」「流失率」的统计需求）

---

#### A2. `user_sentiment` — single string vs start/end/trend triple

| | |
|---|---|
| **期望** | `"neutral"` (单个值) |
| **实际** | `user_sentiment_start: "中性"`, `user_sentiment_end: "满意"`, `sentiment_trend: "改善"` |

**分析**：示例仅给出对话整体情绪快照。当前 Schema 追踪首条→末条情绪变化，
可计算「情绪改善率」等周报 KPI。单值 `"neutral"` 无法表达"从不满到中性"的改善过程。

**评级**：✅ 当前设计更优（支持情绪变化追踪，是周报核心指标之一）

---

#### A3. `resolution` — single string vs summary + type

| | |
|---|---|
| **期望** | `"退款处理，运费商家承担"` |
| **实际** | `resolution_summary: "确认是破损的，我帮您申请退款，退回运费我们承担"` |
| | `resolution_type: "退款+补偿"` |

**分析**：示例使用单一自由文本。当前 Schema 拆分为：
- `resolution_summary`（自然语言概述）
- `resolution_type`（20 种标准化类型，可聚合统计）

**评级**：✅ 结构更优（类型字段可做聚合统计，如"本周退款类占比"）

> ⚠️ 但 `resolution_type = "退款+补偿"` 是**提取错误**（实际只退款无补偿），见下方 B4。

---

#### A4. `issue_category` — free text vs enum + subcategory

| | |
|---|---|
| **期望** | `"商品质量问题"` |
| **实际** | `issue_category: "退货退款"`, `issue_subcategory: "质量问题退款"` |

**分析**：示例将"商品质量问题"作为一级分类。当前 Schema 将"退货退款"作为一级类目、
"质量问题退款"作为二级细分。示例的分类（按问题根因）和当前 Schema（按业务流程）
是不同的分类体系设计。

**评级**：⚠️ 两种分类体系各有利弊。当前 Schema 按业务流程分类更适合客服运营统计
（"退货退款"是可操作的业务动作），但丢失了"质量问题/非质量问题"的细分维度。

---

#### A5. 额外字段 — 当前 Schema 增益

当前输出包含以下示例中不存在的字段：

| 字段 | 实际值 | 周报价值 |
|------|--------|----------|
| `entities.product_names` | `["手机壳", "手机"]` | 高频商品识别 |
| `quality_flag` | `"优秀"` | 运营质量监控 |
| `agent_performance_notes` | `"服务专业，解决问题高效"` | 坐席评估 |
| `is_multi_intent` | `false` | 复杂对话标记 |
| `is_escalated` | `false` | 升级率统计 |
| `is_churned` | `false` | 流失率统计 |
| `requires_followup` | `false` | SLA 跟进管理 |

**评级**：✅ 增益字段有价值，但 `quality_flag` 和 `agent_performance_notes` 的准确性待验证。

---

### 类别 B：提取逻辑缺陷（需要修复的 Bugs）

#### B1. `user_issue_summary` — 模板化生成过于通用

| | |
|---|---|
| **期望** | `"收到商品破损，要求退款"` |
| **实际** | `"用户发起退货退款请求"` |

**根因**：`extractOne()` 中 `issue_summary` 的 else 分支走到了通用模板，未匹配到
`"破损"` 关键词的具体分支。

**代码位置**：`extractor.hpp` 中 issue summary 逻辑——
```cpp
if (containsAny(ut, {"破损", "坏了", "没声音", "不工作"}))
    out.user_issue_summary = "商品存在质量问题，要求退款";
```
实际检查的是 `allUserText`，其中包含 `"我买的手机壳收到是碎的"`。
关键词 `"破损"` 并未出现在用户消息中（用户说的是 `"碎的"`）。

**修改建议**：在质量损坏关键词中增加 `"碎"`、`"裂"`、`"坏"` 等变体：
```cpp
{"破损", "坏了", "没声音", "不工作", "碎的", "碎了", "裂了", "坏了"}
```

---

#### B2. `user_sentiment_start` — 首条情绪误判为"中性"

| | |
|---|---|
| **期望** | `"neutral"` |
| **实际** | `user_sentiment_start: "中性"` |

**分析**：用户首条消息 `"我买的手机壳收到是碎的，要退款"` 表达了不满情绪（收到破损商品），
应判定为"不满"而非"中性"。当前情绪词典中的"不满"关键词（复杂/半天/慢）均不匹配
此语境。但对比例子期望为 `"neutral"`，说明示例定义中的"neutral"为整体对话情绪，
而非首条情绪。

**修改建议**：在 frustrationWords 中增加 `"碎的"`、`"破了"`、`"退款"`（强硬语气）。

---

#### B3. `user_sentiment_end` — 末条情绪误判为"满意"

| | |
|---|---|
| **期望** | `"neutral"` |
| **实际** | `user_sentiment_end: "满意"` |

**根因**：用户末条 `"好的谢谢"` 匹配了 `positiveWords` 中的 `"谢谢"` 和 `"好的"`。
在客服对话语境中，"好的谢谢"更多是礼貌性结束语而非真正满意。

**修改建议**：短句（≤8 字）且含"好的谢谢"时降级为"中性"，或在 positiveWords 中
降低此类礼貌用语的权重。

---

#### B4. `resolution_type` — 误判为"退款+补偿"

| | |
|---|---|
| **期望** | `"退款处理"` (= 全额退款) |
| **实际** | `"退款+补偿"` |

**根因**：`extractor.hpp` 的 resolution_type 逻辑中：
```cpp
else if (containsAny(allAgentText, {"退款", "补偿"}))
    out.resolution_type = "退款+补偿";
```
agent 消息含 `"退款"` 进入了"退款+补偿"分支。此分支优先级应低于纯退款分支。

**修改建议**：交换判断顺序——先判断纯退款，再判断退款+补偿：
```cpp
if (containsAny(allAgentText, {"全额退款", "退款申请"}) && !containsAny(allAgentText, {"补偿", "优惠券"}))
    out.resolution_type = "全额退款";
else if (containsAny(allAgentText, {"退款", "补偿"}))
    out.resolution_type = "退款+补偿";
```

---

#### B5. `entities.product_names` — "手机"为伪正例

| | |
|---|---|
| **期望** | `["手机壳"]` |
| **实际** | `["手机壳", "手机"]` |

**根因**：词典匹配 `"手机"` 时命中了 `"手机壳"` 中的子串。
当前代码虽检查了 `"手机号"` 排除，但未处理 `"手机壳"` 的情况。

**修改建议**：将词典中的 `"手机"` 从通用匹配移除，或先匹配长词后过滤短词子串重复。

---

#### B6. `quality_flag` — 评分过于宽松

| | |
|---|---|
| **期望** | 无对应字段，但此对话属于常规处理，应为 `"正常"` |
| **实际** | `"优秀"` |

**根因**：当前评分卡给此对话打了 ≥70 分：情绪改善 +20、已解决 +15、道歉词 +5、总合 ≥70。
但对一个简单破损退款，这些是标准操作，不应评为优秀。

**修改建议**：提高优秀阈值至 80 分，或引入"对话复杂度"因子：简单场景（turn_count ≤ 3）不加
情绪改善分。

---

## 六、汇总

### 统计

| 类别 | 数量 | 说明 |
|------|------|------|
| ✅ 完全一致 | 3 | conversation_id, channel, turn_count |
| ✅ Schema 优化（设计意图） | 5 | is_resolved, sentiment, resolution, category, 额外字段 |
| ❌ 提取缺陷 | 6 | summary, sentiment_start, sentiment_end, resolution_type, product_names, quality_flag |

### 优先级矩阵

| 优先级 | 缺陷 | 影响 |
|--------|------|------|
| **P0 高** | B4 resolution_type 错误 | 周报统计中「退款+补偿」数据失真 |
| **P0 高** | B1 user_issue_summary 通用化 | 主管无法从摘要了解具体问题 |
| **P1 中** | B5 商品伪正例 | 商品提及统计偏高 |
| **P1 中** | B3 sentiment_end 偏乐观 | 「情绪改善率」虚高 |
| **P2 低** | B2 sentiment_start 偏中性 | 影响情绪趋势判断 |
| **P2 低** | B6 quality_flag 宽松 | 优秀标记膨胀，失去区分度 |

### 结论

当前 Mock 提取器在 **Schema 设计** 上比 Golden Example 更丰富、更贴合周报场景。
但在 **提取准确性** 上存在 6 处缺陷，其中 `resolution_type` 误判和 `user_issue_summary`
过于通用是影响最大的两个问题。建议在下一轮迭代中优先修复 P0 项。
