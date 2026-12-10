#include "doudizhu/transposition.h"
#include <cstring>

namespace doudizhu {

TranspositionTable::TranspositionTable(size_t size_power2)
    : table_(size_power2), mask_(size_power2 - 1) {
    clear();
}

void TranspositionTable::store(uint64_t key, int value, int depth,
                                TTFlag flag, uint32_t best_move) {
    size_t idx = key & mask_;
    TTEntry& e = table_[idx];
    // 替换策略：深度优先（更深的搜索结果保留）
    if (e.key != 0 && e.depth > depth && e.key == key) return;
    e.key       = key;
    e.value     = static_cast<int16_t>(value);
    e.depth     = static_cast<uint8_t>(depth);
    e.flag      = flag;
    e.best_move = best_move;
}

bool TranspositionTable::probe(uint64_t key, int depth, int alpha, int beta,
                                int& out_value, uint32_t& out_best_move) const {
    size_t idx = key & mask_;
    const TTEntry& e = table_[idx];
    if (e.key != key) return false;

    out_best_move = e.best_move;

    if (e.depth >= depth) {
        int v = e.value;
        if (e.flag == TT_EXACT) {
            out_value = v;
            return true;
        }
        if (e.flag == TT_LOWER && v >= beta) {
            out_value = v;
            return true;
        }
        if (e.flag == TT_UPPER && v <= alpha) {
            out_value = v;
            return true;
        }
    }
    return false;
}

void TranspositionTable::clear() {
    std::fill(table_.begin(), table_.end(), TTEntry{});
}

} // namespace doudizhu
