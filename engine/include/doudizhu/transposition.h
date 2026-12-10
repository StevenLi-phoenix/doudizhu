#pragma once
#include <cstdint>
#include <vector>

namespace doudizhu {

enum TTFlag : uint8_t {
    TT_EXACT = 0,
    TT_LOWER, // alpha cutoff：实际值 >= 存储值
    TT_UPPER  // beta cutoff：实际值 <= 存储值
};

struct TTEntry {
    uint64_t key       = 0;
    int16_t  value     = 0;
    uint8_t  depth     = 0;
    TTFlag   flag      = TT_EXACT;
    uint32_t best_move = 0; // Move::encode()
};

class TranspositionTable {
public:
    explicit TranspositionTable(size_t size_power2 = (1u << 22)); // ~4M条目

    void  store(uint64_t key, int value, int depth, TTFlag flag, uint32_t best_move);
    bool  probe(uint64_t key, int depth, int alpha, int beta,
                int& out_value, uint32_t& out_best_move) const;
    void  clear();
    size_t size() const { return table_.size(); }

private:
    std::vector<TTEntry> table_;
    size_t mask_;
};

} // namespace doudizhu
