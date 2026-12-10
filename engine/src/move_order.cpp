#include "doudizhu/move_order.h"
#include <algorithm>
#include <cstring>

namespace doudizhu {

void MoveOrderer::clear() {
    std::memset(history_, 0, sizeof(history_));
    for (int d = 0; d < MAX_DEPTH; ++d)
        killers_[d][0] = killers_[d][1] = Move{};
}

int MoveOrderer::score(const Move& m, int depth, uint32_t tt_best,
                        int player) const {
    if (m.is_pass()) return -10000;
    if (m.encode() == tt_best) return 100000;
    if (m.type == MOVE_ROCKET) return 90000;
    if (m.type == MOVE_BOMB)   return 80000 + m.rank;

    // killer move
    if (depth < MAX_DEPTH) {
        if (m == killers_[depth][0]) return 50000;
        if (m == killers_[depth][1]) return 49000;
    }

    // history heuristic
    int hist = 0;
    if (m.type < NUM_MOVE_TYPES && m.rank < 15)
        hist = history_[player][m.type][m.rank];

    // 基础分：按牌型和点数给分
    int base = 0;
    switch (m.type) {
        case MOVE_ROCKET:        base = 9000; break;
        case MOVE_BOMB:          base = 8000; break;
        case MOVE_AIRPLANE_PAIR: base = 600; break;
        case MOVE_AIRPLANE_SOLO: base = 500; break;
        case MOVE_CHAIN_TRIO:    base = 450; break;
        case MOVE_CHAIN_PAIR:    base = 400; break;
        case MOVE_CHAIN_SOLO:    base = 350 + m.length * 10; break;
        case MOVE_FOUR_TWO_PAIR: base = 300; break;
        case MOVE_FOUR_TWO_SOLO: base = 280; break;
        case MOVE_TRIO_PAIR:     base = 250; break;
        case MOVE_TRIO_SOLO:     base = 230; break;
        case MOVE_TRIO:          base = 200; break;
        case MOVE_PAIR:          base = 150; break;
        case MOVE_SOLO:          base = 100 + m.rank; break;
        default: break;
    }
    return base + hist;
}

void MoveOrderer::sort(std::vector<Move>& moves, int depth,
                        uint32_t tt_best_encoded, int current_player) const {
    std::stable_sort(moves.begin(), moves.end(),
        [&](const Move& a, const Move& b) {
            return score(a, depth, tt_best_encoded, current_player)
                 > score(b, depth, tt_best_encoded, current_player);
        });
}

void MoveOrderer::update_history(const Move& m, int player, int depth) {
    if (m.is_pass() || m.type >= NUM_MOVE_TYPES || m.rank >= 15) return;
    history_[player][m.type][m.rank] += depth * depth;
    // 防止溢出
    if (history_[player][m.type][m.rank] > 1000000)
        for (int t = 0; t < NUM_MOVE_TYPES; ++t)
            for (int r = 0; r < 15; ++r)
                history_[player][t][r] /= 2;
}

void MoveOrderer::update_killer(const Move& m, int depth) {
    if (m.is_pass() || depth >= MAX_DEPTH) return;
    if (!(m == killers_[depth][0])) {
        killers_[depth][1] = killers_[depth][0];
        killers_[depth][0] = m;
    }
}

} // namespace doudizhu
