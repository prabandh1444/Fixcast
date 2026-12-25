#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

struct SymbolRegistry
{
    std::unordered_map<uint16_t, std::string> locate_to_sym;   // ITCH encoder: locate -> FIX tag 55
    std::unordered_map<std::string, uint32_t> sym_to_local_id; // Feed handler: FIX tag 55 -> dense 0..N-1
};

SymbolRegistry load_symbols(const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open())
    {
        throw std::runtime_error("Unable to open symbols file: " + path);
    }

    SymbolRegistry reg;
    std::string line;

    std::getline(file, line);  // skip header: local_id,stock_locate,symbol
    while (std::getline(file, line))
    {
        if (line.empty()) continue;
        if (line.back() == '\r') line.pop_back();

        size_t c1 = line.find(',');
        if (c1 == std::string::npos) continue;
        size_t c2 = line.find(',', c1 + 1);
        if (c2 == std::string::npos) continue;

        uint32_t local_id = static_cast<uint32_t>(std::stoul(line.substr(0, c1)));
        uint16_t locate = static_cast<uint16_t>(std::stoul(line.substr(c1 + 1, c2 - c1 - 1)));
        std::string sym = line.substr(c2 + 1);

        reg.sym_to_local_id[sym] = local_id;
        reg.locate_to_sym[locate] = std::move(sym);
    }

    return reg;
}