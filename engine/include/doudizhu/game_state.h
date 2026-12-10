#pragma once
#include "card_set.h"
#include "move.h"

namespace doudizhu {

struct GameState {
    CardSet hands[NUM_PLAYERS];
    uint8_t current_player  = LANDLORD;
    uint8_t pass_count      = 0;    // 连续 PASS 次数
    Move    last_move;              // 台面上最后一手非 PASS 牌
    uint8_t last_move_player = LANDLORD;

    // 当前玩家是否可以自由出牌（开局或连续两个 PASS）
    bool is_free_play() const { return pass_count >= 2 || last_move.is_pass(); }

    // 执行出牌，返回新状态
    GameState apply(const Move& m) const;

    // 游戏是否结束（某方手牌为空）
    bool is_terminal() const;

    // 胜者：0=地主赢，1=农民赢（仅在 is_terminal() 时有效）
    int winner() const;

    // Zobrist 增量哈希
    uint64_t hash() const;

    // 各玩家剩余牌数
    int cards_remaining(int player) const {
        return hands[player].total();
    }
};

} // namespace doudizhu
