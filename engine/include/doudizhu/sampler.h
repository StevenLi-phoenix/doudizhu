#pragma once
#include "card_set.h"
#include <array>
#include <cstdint>

namespace doudizhu {

// 在已知自己手牌和已出牌的情况下，为对手随机采样合法手牌
class DealSampler {
public:
    explicit DealSampler(uint64_t seed = 12345);

    // 采样一次：返回三位玩家的手牌（my_player 的牌固定为 my_hand）
    // remaining[p]: 每位玩家剩余牌数（由外部维护）
    std::array<CardSet, NUM_PLAYERS> sample(
        int my_player,
        const CardSet& my_hand,
        const CardSet& played_cards,
        const int remaining[NUM_PLAYERS]);

    void set_seed(uint64_t seed) { rng_ = seed; }

private:
    uint64_t rng_;

    uint64_t next_rand();
    void fisher_yates(std::vector<Rank>& ranks); // 按实际张数展开
};

} // namespace doudizhu
