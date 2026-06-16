#include <iostream>
#include <fstream>
#include <iomanip>
#include <string>
#include <nlohmann/json.hpp>
#include "extractor.hpp"

// Minimal path helper — avoids std::filesystem (which needs -lstdc++fs on GCC<8)
namespace path {
inline std::string parentPath(const std::string& p) {
    auto pos = p.find_last_of("/\\");
    return (pos == std::string::npos) ? "" : p.substr(0, pos);
}
inline bool exists(const std::string& p) {
    std::ifstream f(p);
    return f.good();
}
inline std::string absolute(const std::string& p) {
    // simple — just return as-is; user controls cwd
    return p;
}
}

using json = nlohmann::json;

int main(int argc, char* argv[]) {
    // resolve paths relative to cwd
    std::string inputPath  = "data/task2_conversations.json";
    std::string outputPath = "output/result.json";

    if (argc >= 2) inputPath  = argv[1];
    if (argc >= 3) outputPath = argv[2];

    std::cout << "=== Task2 Mock Extractor (C++17 + nlohmann/json) ===" << std::endl;
    std::cout << "Input:  " << path::absolute(inputPath) << std::endl;
    std::cout << "Output: " << path::absolute(outputPath) << std::endl << std::endl;

    // ── 1. Read raw data ──
    if (!path::exists(inputPath)) {
        std::cerr << "ERROR: input file not found: " << inputPath << std::endl;
        return 1;
    }

    std::ifstream ifs(inputPath);
    json raw;
    try {
        ifs >> raw;
    } catch (const std::exception& e) {
        std::cerr << "ERROR parsing JSON: " << e.what() << std::endl;
        return 1;
    }
    ifs.close();

    if (!raw.is_array()) {
        std::cerr << "ERROR: expected a JSON array at top level" << std::endl;
        return 1;
    }

    std::cout << "Read " << raw.size() << " raw conversations." << std::endl;

    // ── 2. Extract ──
    auto enriched = csx::extractAll(raw);
    std::cout << "Extracted " << enriched.size() << " enriched conversations." << std::endl;

    // ── 3. Convert to JSON ──
    json result = json::array();
    for (size_t i = 0; i < enriched.size(); ++i) {
        try {
            result.push_back(csx::toJson(enriched[i]));
        } catch (const std::exception& e) {
            std::cerr << "ERROR converting record " << i
                      << " (id=" << enriched[i].conversation_id << "): "
                      << e.what() << std::endl;
            return 1;
        }
    }

    // ── 4. Write output ──
    {
        // ensure output directory exists
        std::string dir = path::parentPath(outputPath);
        if (!dir.empty()) {
            std::string cmd = "mkdir -p \"" + dir + "\" 2>/dev/null";
            (void)system(cmd.c_str());
        }
    }
    std::ofstream ofs(outputPath);
    ofs << std::setw(2) << result << std::endl;
    ofs.close();

    std::cout << "Written " << result.size() << " records to " << path::absolute(outputPath) << std::endl;

    // ── 5. Summary stats ──
    int resolved = 0, pending = 0, abandoned = 0, transferred = 0, unresolved = 0;
    int online = 0, phone = 0;
    int churned = 0, escalated = 0, followup = 0;
    for (const auto& c : enriched) {
        if (c.is_resolved == "已解决") resolved++;
        else if (c.is_resolved == "待跟进") pending++;
        else if (c.is_resolved == "用户放弃") abandoned++;
        else if (c.is_resolved == "转接中") transferred++;
        else unresolved++;

        if (c.channel == "在线") online++; else phone++;
        if (c.is_churned) churned++;
        if (c.is_escalated) escalated++;
        if (c.requires_followup) followup++;
    }

    std::cout << "\n┌──────────────────────────┐" << std::endl;
    std::cout << "│        Summary           │" << std::endl;
    std::cout << "├──────────────────────────┤" << std::endl;
    std::cout << "│ Total:      " << std::setw(3) << enriched.size() << "          │" << std::endl;
    std::cout << "│ Online:     " << std::setw(3) << online << "          │" << std::endl;
    std::cout << "│ Phone:      " << std::setw(3) << phone << "          │" << std::endl;
    std::cout << "│ Resolved:   " << std::setw(3) << resolved << " (" << (resolved * 100 / enriched.size()) << "%)   │" << std::endl;
    std::cout << "│ Pending:    " << std::setw(3) << pending << "          │" << std::endl;
    std::cout << "│ Abandoned:  " << std::setw(3) << abandoned << "          │" << std::endl;
    std::cout << "│ Churned:    " << std::setw(3) << churned << "          │" << std::endl;
    std::cout << "│ Escalated:  " << std::setw(3) << escalated << "          │" << std::endl;
    std::cout << "│ Followup:   " << std::setw(3) << followup << "          │" << std::endl;
    std::cout << "└──────────────────────────┘" << std::endl;

    return 0;
}
