#pragma once
#include "move.h"
#include <vector>

namespace doudizhu {

constexpr int MAX_DEPTH = 64;

class MoveOrderer {
public:
    MoveOrderer() = default;

    // 对着法列表排序（原地）
    void sort(std::vector<Move>& moves, int depth,
              uint32_t tt_best_encoded, int current_player) const;

    // 更新历史启发表（搜索产生 beta 截断时调用）
    void update_history(const Move& m, int player, int depth);

    // 更新 killer 表
    void update_killer(const Move& m, int depth);

    void clear();

private:
    int score(const Move& m, int depth, uint32_t tt_best,
              int player) const;

    Move killers_[MAX_DEPTH][2];
    int  history_[NUM_PLAYERS][NUM_MOVE_TYPES][15] = {};
};

} // namespace doudizhu
