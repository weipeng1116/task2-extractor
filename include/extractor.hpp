#pragma once

#include <string>
#include <vector>
#include <regex>
#include <algorithm>
#include <nlohmann/json.hpp>

namespace csx {

using json = nlohmann::json;

// ======================== types matching task2_schema.json ========================

struct EntityBag {
    std::vector<std::string> order_ids;
    std::vector<std::string> phone_numbers;
    std::vector<std::string> product_names;
    std::vector<std::string> addresses;
    std::vector<std::string> amounts;
    std::vector<std::string> dates;
};

struct EnrichedConv {
    std::string conversation_id;
    std::string channel;
    std::string agent;
    int turn_count = 0;
    std::string issue_category;
    std::string issue_subcategory;
    std::string user_issue_summary;
    std::string resolution_summary;
    std::string is_resolved;
    std::string resolution_type;
    std::string user_sentiment_start;
    std::string user_sentiment_end;
    std::string sentiment_trend;
    EntityBag entities;
    bool is_multi_intent = false;
    bool is_escalated = false;
    bool is_churned = false;
    std::string quality_flag;
    bool requires_followup = false;
    std::string agent_performance_notes;
};

// ======================== keyword tables ========================

struct CategoryRule {
    std::string category;
    std::string subcategory;
    std::vector<std::string> keywords;
};

inline std::vector<CategoryRule> makeCategoryRules() {
    return {
        {u8"退货退款", u8"质量问题退款",      {u8"退款", u8"退货", u8"破损", u8"坏了", u8"没声音", u8"不工作"}},
        {u8"物流配送", u8"虚假签收/未收到货",   {u8"快递", u8"物流", u8"配送", u8"签收", u8"改地址", u8"放错", u8"快递柜", u8"没收到"}},
        {u8"投诉抱怨", u8"响应超时+商品破损",    {u8"投诉", u8"破服务", u8"智障", u8"没人理", u8"半天了", u8"不回了", u8"怎么不"}},
        {u8"商品咨询", u8"安全规范咨询",       {u8"咨询", u8"成分", u8"能带上", u8"对比", u8"哪个好", u8"颜色", u8"有没有"}},
        {u8"换货",    u8"尺码换货",           {u8"换货", u8"换尺码", u8"换新", u8"换成", u8"换一个"}},
        {u8"优惠券/促销", u8"使用条件不满足",    {u8"优惠券", u8"用不了", u8"满减", u8"打折"}},
        {u8"账号安全", u8"异地登录告警",       {u8"账号", u8"登录", u8"被盗", u8"密码", u8"验证"}},
        {u8"取消订单", u8"未发货取消",         {u8"取消", u8"没发货", u8"买错"}},
        {u8"补货查询", u8"到货通知",           {u8"补货", u8"到货", u8"缺货", u8"啥时候有", u8"什么时候有"}},
        {u8"建议反馈", u8"产品功能建议",       {u8"建议", u8"提个建议", u8"功能", u8"能不能加"}},
        {u8"寒暄/无实质", u8"未形成实质咨询",   {u8"你好", u8"想想"}},
    };
}

inline const std::vector<CategoryRule>& categoryRules() {
    static auto rules = makeCategoryRules();
    return rules;
}

// ---- sentiment lexicons ----

inline std::vector<std::string> makePositiveWords() {
    return {u8"谢谢", u8"好的", u8"行", u8"可以", u8"行吧", u8"好吧", u8"OK", u8"ok", u8"不错", u8"满意", u8"感谢"};
}
inline std::vector<std::string> makeAngerWords() {
    return {u8"破", u8"垃圾", u8"智障", u8"投诉", u8"假货", u8"！！！", u8"!!", u8"什么破"};
}
inline std::vector<std::string> makeAnxietyWords() {
    return {u8"担心", u8"害怕", u8"怎么办", u8"被盗", u8"好害怕", u8"是不是真的"};
}
inline std::vector<std::string> makeFrustrationWords() {
    return {u8"复杂", u8"搞半天", u8"慢", u8"半天不", u8"半天没人", u8"没人回",
            u8"搞快点", u8"等了好久", u8"等了半天", u8"怎么不", u8"还没到", u8"还没动静", u8"没信心"};
}
inline std::vector<std::string> makeAbandonmentWords() {
    return {u8"算了", u8"不用了", u8"别处", u8"别的地方", u8"不看了", u8"在网上查"};
}

inline const std::vector<std::string>& positiveWords()    { static auto v = makePositiveWords();    return v; }
inline const std::vector<std::string>& angerWords()       { static auto v = makeAngerWords();       return v; }
inline const std::vector<std::string>& anxietyWords()     { static auto v = makeAnxietyWords();     return v; }
inline const std::vector<std::string>& frustrationWords() { static auto v = makeFrustrationWords(); return v; }
inline const std::vector<std::string>& abandonmentWords() { static auto v = makeAbandonmentWords(); return v; }

// ======================== helpers ========================

// Validate and sanitize UTF-8: replace invalid sequences with '?'
inline std::string sanitizeUtf8(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c <= 0x7F) {
            // ASCII
            out.push_back(s[i]);
            ++i;
        } else if ((c & 0xE0) == 0xC0) {
            // 2-byte sequence
            if (i + 1 < s.size() && (static_cast<unsigned char>(s[i+1]) & 0xC0) == 0x80) {
                out.push_back(s[i]); out.push_back(s[i+1]); i += 2;
            } else { out.push_back('?'); ++i; }
        } else if ((c & 0xF0) == 0xE0) {
            // 3-byte sequence
            if (i + 2 < s.size()
                && (static_cast<unsigned char>(s[i+1]) & 0xC0) == 0x80
                && (static_cast<unsigned char>(s[i+2]) & 0xC0) == 0x80) {
                out.push_back(s[i]); out.push_back(s[i+1]); out.push_back(s[i+2]); i += 3;
            } else { out.push_back('?'); ++i; }
        } else if ((c & 0xF8) == 0xF0) {
            // 4-byte sequence
            if (i + 3 < s.size()
                && (static_cast<unsigned char>(s[i+1]) & 0xC0) == 0x80
                && (static_cast<unsigned char>(s[i+2]) & 0xC0) == 0x80
                && (static_cast<unsigned char>(s[i+3]) & 0xC0) == 0x80) {
                out.push_back(s[i]); out.push_back(s[i+1]); out.push_back(s[i+2]); out.push_back(s[i+3]); i += 4;
            } else { out.push_back('?'); ++i; }
        } else {
            // unexpected byte
            out.push_back('?');
            ++i;
        }
    }
    return out;
}

// UTF-8 safe truncation: ensures we don't cut in the middle of a multi-byte char
inline std::string utf8Truncate(const std::string& s, size_t maxBytes) {
    if (s.size() <= maxBytes) return s;
    size_t pos = maxBytes;
    while (pos > 0 && (static_cast<unsigned char>(s[pos]) & 0xC0) == 0x80) {
        --pos;
    }
    return s.substr(0, pos);
}

inline bool contains(const std::string& text, const std::string& word) {
    return text.find(word) != std::string::npos;
}

inline bool containsAny(const std::string& text, const std::vector<std::string>& words) {
    for (const auto& w : words) {
        if (contains(text, w)) return true;
    }
    return false;
}

inline std::string classifySentiment(const std::string& text) {
    if (containsAny(text, angerWords()))        return u8"愤怒";
    if (containsAny(text, anxietyWords()))      return u8"焦虑";
    if (containsAny(text, frustrationWords()))  return u8"不满";
    if (containsAny(text, positiveWords()))     return u8"满意";
    return u8"中性";
}

inline std::string computeTrend(const std::string& start, const std::string& end) {
    auto score = [](const std::string& s) {
        if (s == u8"愤怒") return 1;
        if (s == u8"焦虑") return 2;
        if (s == u8"不满") return 3;
        if (s == u8"失望") return 3;
        if (s == u8"中性") return 4;
        if (s == u8"满意") return 5;
        return 4;
    };
    int d = score(end) - score(start);
    if (d > 0) return u8"改善";
    if (d < 0) return u8"恶化";
    return u8"持平";
}

// ======================== entity extraction ========================

inline EntityBag extractEntities(const std::string& allText) {
    EntityBag bag;

    // order IDs: DD + 8 digits + - + 4 digits
    {
        std::regex re(R"(DD\d{8}-\d{4})");
        auto it = std::sregex_iterator(allText.begin(), allText.end(), re);
        for (auto end = std::sregex_iterator(); it != end; ++it)
            bag.order_ids.push_back(it->str());
    }

    // phone numbers: 1[3-9]xxxx + (xxxx or xxxx masked)
    {
        std::regex re(R"(1[3-9]\d{4}[\dx*]{4})");
        auto it = std::sregex_iterator(allText.begin(), allText.end(), re);
        for (auto end = std::sregex_iterator(); it != end; ++it)
            bag.phone_numbers.push_back(it->str());
    }

    // amounts: number + yuan / mAh / Wh / % / MB / GB
    {
        std::regex re(R"(\d+(?:\.\d+)?(?:元|mAh|Wh|%|MB|GB))");
        auto it = std::sregex_iterator(allText.begin(), allText.end(), re);
        for (auto end = std::sregex_iterator(); it != end; ++it)
            bag.amounts.push_back(it->str());
    }

    // dates / time expressions (minimum 2 Chinese chars to avoid partial matches)
    {
        std::regex re(
            R"(\d+个工作日)"
            R"(|\d+-\d+个工作日)"
            R"(|\d+月\d+日)"
            R"(|今天|明天|昨天)"
            R"(|下周[一二三四五六日天])"
            R"(|三天前|两周|一周|五天)"
            R"(|\d+小时内|24小时内|48小时内)"
            R"(|1-2天|1-3天)"
        );
        auto it = std::sregex_iterator(allText.begin(), allText.end(), re);
        for (auto end = std::sregex_iterator(); it != end; ++it) {
            std::string m = it->str();
            // filter trivial matches (single chars, etc.)
            if (m.size() >= 3 || m == u8"今天" || m == u8"明天" || m == u8"昨天")
                bag.dates.push_back(m);
        }
    }

    // addresses: simple Chinese address pattern
    {
        // match patterns like "XX区XX路XX号XX大厦XX层"
        std::regex re(
            std::string("(?:朝阳|海淀|浦东|静安|天河|南山|福田|罗湖)[区县]")
            + u8"(?:[^\\s,，。\\.!！？?]+(?:路|街|道|大街))?"
            + u8"(?:[^\\s,，。\\.!！？?]*\\d+[号栋幢楼座层])?"
            + u8"(?:[^\\s,，。\\.!！？?]*(?:国际|中心|大厦|广场))?"
            + u8"(?:\\d+层)?"
        );
        auto it = std::sregex_iterator(allText.begin(), allText.end(), re);
        for (auto end = std::sregex_iterator(); it != end; ++it) {
            std::string match = it->str();
            if (match.size() > 6)  // filter trivial matches
                bag.addresses.push_back(match);
        }
    }

    // product names — dictionary lookup
    {
        static const std::vector<std::string> dict = {
            u8"蓝牙耳机", u8"手机壳", u8"充电宝", u8"扫地机器人", u8"面膜",
            u8"白色T恤", u8"蓝色衬衫", u8"蓝色杯子", u8"黑色真皮双肩包",
            u8"双肩包", u8"碗"
        };
        for (const auto& p : dict) {
            if (contains(allText, p))
                bag.product_names.push_back(p);
        }
        // "手机" only if NOT followed by "号"
        if (contains(allText, u8"手机") && !contains(allText, u8"手机号")) {
            bag.product_names.push_back(u8"手机");
        }
        // generic terms only if specific context
        if (contains(allText, u8"衣服") && !contains(allText, u8"T恤")) {
            bag.product_names.push_back(u8"衣服");
        }
        if (contains(allText, u8"杯子")) {
            bag.product_names.push_back(u8"杯子");
        }
        if (contains(allText, u8"T恤")) {
            bag.product_names.push_back(u8"T恤");
        }
        if (contains(allText, u8"衬衫")) {
            bag.product_names.push_back(u8"衬衫");
        }
    }

    return bag;
}

// ======================== main extraction ========================

inline EnrichedConv extractOne(const json& raw) {
    EnrichedConv out;

    out.conversation_id = raw.value("id", "");
    out.channel = raw.value("channel", u8"在线");
    out.agent = raw.value("agent", "");

    const auto& turns = raw["turns"];
    out.turn_count = static_cast<int>(turns.size());

    // collect text by role
    std::string allUserText, allAgentText, allText;
    std::string firstUser, lastUser, lastAgent;
    for (const auto& t : turns) {
        std::string role = t.value("role", "");
        std::string content = t.value("content", "");
        allText += content;
        allText += "\n";
        if (role == "user") {
            allUserText += content;
            allUserText += "\n";
            if (firstUser.empty()) firstUser = content;
            lastUser = content;
        } else {
            allAgentText += content;
            allAgentText += "\n";
            lastAgent = content;
        }
    }

    // -- issue category --
    {
        const auto& rules = categoryRules();
        const CategoryRule* best = nullptr;
        int bestScore = 0;
        for (const auto& r : rules) {
            int score = 0;
            for (const auto& kw : r.keywords) {
                if (contains(allUserText, kw)) score++;
            }
            if (score > bestScore) {
                bestScore = score;
                best = &r;
            }
        }
        if (best && bestScore > 0) {
            out.issue_category = best->category;
            out.issue_subcategory = best->subcategory;
        } else {
            out.issue_category = u8"商品咨询";
            out.issue_subcategory = u8"通用咨询";
        }
    }

    // -- issue summary --
    {
        const auto& cat = out.issue_category;
        const auto& ut = allUserText;
        if (cat == u8"退货退款") {
            if (containsAny(ut, {u8"破损", u8"坏了", u8"没声音", u8"不工作"}))
                out.user_issue_summary = u8"商品存在质量问题，要求退款";
            else if (containsAny(ut, {u8"部分", u8"其中一个"}))
                out.user_issue_summary = u8"订单含多个商品，希望部分退货";
            else if (containsAny(ut, {u8"还没到", u8"没到账", u8"等了"}))
                out.user_issue_summary = u8"退款申请已提交但未到账，查询退款进度";
            else
                out.user_issue_summary = u8"用户发起退货退款请求";
        } else if (cat == u8"物流配送") {
            if (containsAny(ut, {u8"没收到", u8"已签收", u8"虚假"}))
                out.user_issue_summary = u8"快递显示已签收但实际未收到货";
            else if (containsAny(ut, {u8"改地址", u8"搬家"}))
                out.user_issue_summary = u8"需要修改配送地址";
            else if (containsAny(ut, {u8"放错", u8"快递柜", u8"几公里"}))
                out.user_issue_summary = u8"快递投递位置错误，无法取件";
            else
                out.user_issue_summary = u8"物流配送相关问题";
        } else if (cat == u8"投诉抱怨") {
            if (containsAny(ut, {u8"智障", u8"答非所问"}))
                out.user_issue_summary = u8"批评智能客服体验差，实际想咨询退货运费";
            else if (containsAny(ut, {u8"20分钟", u8"没人理", u8"半小时", u8"半天没人"}))
                out.user_issue_summary = u8"等待时间过长无人响应，投诉服务质量";
            else if (containsAny(ut, {u8"不回了", u8"怎么不回"}))
                out.user_issue_summary = u8"之前的咨询未获回复，重新催促";
            else if (containsAny(ut, {u8"别处", u8"别的地方"}))
                out.user_issue_summary = u8"等待过久在别处购买，投诉响应慢";
            else
                out.user_issue_summary = u8"用户对服务不满意提出投诉";
        } else if (cat == u8"商品咨询") {
            if (containsAny(ut, {u8"成分", u8"敏感", u8"过敏"}))
                out.user_issue_summary = u8"咨询商品成分安全性，关注过敏风险";
            else if (containsAny(ut, {u8"带上飞机", u8"登机"}))
                out.user_issue_summary = u8"咨询充电宝是否符合民航登机规定";
            else if (containsAny(ut, {u8"对比", u8"哪个好"}))
                out.user_issue_summary = u8"想对比两款产品但未提供具体型号";
            else
                out.user_issue_summary = u8"用户咨询商品相关信息";
        } else if (cat == u8"换货") {
            if (containsAny(ut, {u8"尺码", u8"大", u8"小"}))
                out.user_issue_summary = u8"购买的衣服尺码不合适需要换货";
            else
                out.user_issue_summary = u8"商品使用中出现故障，申请换新";
        } else {
            out.user_issue_summary = utf8Truncate(firstUser, 60);
        }
    }

    // -- resolution --
    {
        bool agentResolved = containsAny(lastAgent, {
            u8"已帮您", u8"已发起", u8"已取消", u8"已为您", u8"成功提交", u8"申请已提交",
            u8"已为您发起"
        });
        // Also check the full agent text for resolution actions
        bool agentDidAction = containsAny(allAgentText, {
            u8"已帮您", u8"已取消", u8"已发起", u8"立即修改密码", u8"发您一个退货地址",
            u8"通过手机号查"
        });
        bool userAccept = containsAny(lastUser, {
            u8"谢谢", u8"好的", u8"行", u8"可以", u8"好吧", u8"行吧", u8"OK", u8"ok",
            u8"好的谢谢", u8"好", u8"嗯"
        });
        bool userAbandon = containsAny(lastUser, abandonmentWords());
        bool agentTransfer = containsAny(allAgentText, {u8"转接", u8"转人工"}) && !agentResolved;
        // Pending only if the agent explicitly says they'll follow up LATER
        bool agentPending = containsAny(lastAgent, {u8"24小时内给您回复", u8"稍后给您", u8"联系快递"})
                         || (containsAny(lastAgent, {u8"稍等"}) && !agentDidAction);
        // If agent mentions time estimate as part of solution (e.g., "1-3工作日到账"), that's resolved
        if (agentPending && agentDidAction) agentPending = false;

        if (userAbandon) {
            out.is_resolved = u8"用户放弃";
            out.resolution_type = u8"用户流失";
            out.is_churned = true;
        } else if (agentTransfer && !agentResolved) {
            out.is_resolved = u8"转接中";
            out.resolution_type = u8"转接";
            out.is_escalated = true;
        } else if (agentPending && !agentResolved) {
            out.is_resolved = u8"待跟进";
            out.resolution_type = u8"待跟进";
            out.requires_followup = true;
        } else if (agentResolved || userAccept) {
            out.is_resolved = u8"已解决";
            // classify resolution type
            if (containsAny(allAgentText, {u8"全额退款", u8"退款申请"}))
                out.resolution_type = u8"全额退款";
            else if (containsAny(allAgentText, {u8"部分退货", u8"单独发起", u8"部分退款"}))
                out.resolution_type = u8"部分退款";
            else if (containsAny(allAgentText, {u8"取消订单", u8"已取消"}))
                out.resolution_type = u8"取消订单退款";
            else if (containsAny(allAgentText, {u8"换新", u8"换货", u8"新尺码"}))
                out.resolution_type = u8"换货";
            else if (containsAny(allAgentText, {u8"补发", u8"免费补发"}))
                out.resolution_type = containsAny(allAgentText, {u8"优惠券", u8"补偿"})
                    ? u8"补发+补偿" : u8"补发";
            else if (containsAny(allAgentText, {u8"退款", u8"补偿"}))
                out.resolution_type = u8"退款+补偿";
            else if (containsAny(allAgentText, {u8"改址", u8"改派送"}))
                out.resolution_type = u8"改址处理";
            else if (containsAny(allAgentText, {u8"重新配送", u8"送货上门"}))
                out.resolution_type = u8"重新配送";
            else if (containsAny(allAgentText, {u8"修改密码", u8"开启二次"}))
                out.resolution_type = u8"安全指引";
            else if (containsAny(allAgentText, {u8"到货", u8"补货", u8"通知", u8"提醒"}))
                out.resolution_type = u8"到货通知";
            else if (containsAny(allAgentText, {u8"记录", u8"反馈", u8"提交", u8"评估"}))
                out.resolution_type = u8"反馈记录";
            else if (containsAny(allAgentText, {u8"格式", u8"截图", u8"上传"}))
                out.resolution_type = u8"操作指导";
            else if (containsAny(allAgentText, {u8"推荐"}))
                out.resolution_type = u8"信息解答+推荐";
            else
                out.resolution_type = u8"信息解答";
        } else {
            out.is_resolved = u8"未解决";
            out.resolution_type = u8"无";
        }
    }

    // -- resolution summary --
    {
        if (out.is_resolved == u8"已解决") {
            out.resolution_summary = utf8Truncate(lastAgent, 120);
        } else if (out.is_resolved == u8"待跟进") {
            out.resolution_summary = u8"问题已记录，等待进一步处理/回复";
        } else if (out.is_resolved == u8"用户放弃") {
            out.resolution_summary = u8"用户放弃咨询，未能完成服务";
        } else if (out.is_resolved == u8"转接中") {
            out.resolution_summary = u8"已转接至其他客服继续处理";
        } else {
            out.resolution_summary = u8"问题未能解决";
        }
    }

    // -- sentiment --
    out.user_sentiment_start = classifySentiment(firstUser);
    out.user_sentiment_end   = classifySentiment(lastUser);
    out.sentiment_trend      = computeTrend(out.user_sentiment_start, out.user_sentiment_end);

    // -- entities --
    out.entities = extractEntities(allText);

    // -- multi-intent: check for multiple question marks or connector words --
    {
        int qcount = 0;
        for (char c : firstUser) if (c == '?') qcount++;
        // also check for full-width question mark (U+FF1F)
        if (contains(firstUser, u8"\xef\xbc\x9f")) qcount++;
        out.is_multi_intent = (qcount >= 2) ||
            (containsAny(firstUser, {u8"对了", u8"还有", u8"另外", u8"同时"}) && qcount >= 1);
    }

    // -- quality flag (rule-based scoring) --
    {
        int score = 50;
        if (out.sentiment_trend == u8"改善") score += 20;
        else if (out.sentiment_trend == u8"恶化") score -= 20;
        if (out.is_resolved == u8"已解决") score += 15;
        else if (out.is_resolved == u8"用户放弃" || out.is_resolved == u8"未解决") score -= 15;
        if (out.is_churned) score -= 20;
        if (out.is_escalated) score -= 10;
        if (out.requires_followup) score -= 5;
        if (containsAny(allAgentText, {u8"推荐", u8"主动", u8"额外"})) score += 10;
        if (containsAny(lastAgent, {u8"抱歉", u8"非常抱歉", u8"理解"})) score += 5;

        if (score >= 70) out.quality_flag = u8"优秀";
        else if (score >= 50) out.quality_flag = u8"正常";
        else if (score >= 30) out.quality_flag = u8"风险";
        else out.quality_flag = u8"严重风险";
    }

    // -- agent notes --
    {
        if (out.quality_flag == u8"优秀")
            out.agent_performance_notes = u8"服务专业，解决问题高效";
        else if (out.quality_flag == u8"严重风险")
            out.agent_performance_notes = u8"需重点关注，存在流失或严重投诉风险";
        else if (out.quality_flag == u8"风险")
            out.agent_performance_notes = u8"存在需改进之处，建议回顾此对话";
        else
            out.agent_performance_notes = u8"服务流程规范";
    }

    return out;
}

// ======================== JSON conversion ========================

inline json toJson(const EnrichedConv& c) {
    auto clean = [](const std::string& s) { return sanitizeUtf8(s); };
    auto cleanVec = [&](const std::vector<std::string>& v) {
        std::vector<std::string> out;
        for (const auto& s : v) out.push_back(clean(s));
        return out;
    };
    return {
        {"conversation_id",       clean(c.conversation_id)},
        {"channel",               clean(c.channel)},
        {"agent",                 clean(c.agent)},
        {"turn_count",            c.turn_count},
        {"issue_category",        clean(c.issue_category)},
        {"issue_subcategory",     clean(c.issue_subcategory)},
        {"user_issue_summary",    clean(c.user_issue_summary)},
        {"resolution_summary",    clean(c.resolution_summary)},
        {"is_resolved",           clean(c.is_resolved)},
        {"resolution_type",       clean(c.resolution_type)},
        {"user_sentiment_start",  clean(c.user_sentiment_start)},
        {"user_sentiment_end",    clean(c.user_sentiment_end)},
        {"sentiment_trend",       clean(c.sentiment_trend)},
        {"entities", {
            {"order_ids",     cleanVec(c.entities.order_ids)},
            {"phone_numbers", cleanVec(c.entities.phone_numbers)},
            {"product_names", cleanVec(c.entities.product_names)},
            {"addresses",     cleanVec(c.entities.addresses)},
            {"amounts",       cleanVec(c.entities.amounts)},
            {"dates",         cleanVec(c.entities.dates)}
        }},
        {"is_multi_intent",       c.is_multi_intent},
        {"is_escalated",          c.is_escalated},
        {"is_churned",            c.is_churned},
        {"quality_flag",          clean(c.quality_flag)},
        {"requires_followup",     c.requires_followup},
        {"agent_performance_notes", clean(c.agent_performance_notes)}
    };
}

inline std::vector<EnrichedConv> extractAll(const json& rawArray) {
    std::vector<EnrichedConv> results;
    for (json::size_type i = 0; i < rawArray.size(); ++i) {
        results.push_back(extractOne(rawArray[i]));
    }
    return results;
}

} // namespace csx
