#pragma once
#include "card_set.h"
#include "game_state.h"

namespace doudizhu {

struct HandDecomposition {
    int num_moves    = 0;  // 清手所需最少出牌步数
    int num_bombs    = 0;
    bool has_rocket  = false;
    int num_chains   = 0;
    int num_solo_low = 0;  // 点数 < RANK_10 的单牌数
};

class Evaluator {
public:
    // 静态手牌评分（越高越好，地主视角正值）
    static int evaluate_hand(const CardSet& hand);

    // 手牌最优分解（最少步数清空）
    static HandDecomposition decompose(const CardSet& hand);

    // 全局局面评分：地主占优为正，农民占优为负
    static int evaluate_state(const GameState& state);

    // 当前玩家能否一步清手（给定台面出牌）
    static bool can_win_immediately(const CardSet& hand, const Move& to_beat);

    // clear the thread-local evaluate_hand cache
    static void clear_cache();
};

} // namespace doudizhu
