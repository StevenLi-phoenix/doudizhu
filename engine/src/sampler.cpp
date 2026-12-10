#include "doudizhu/sampler.h"
#include <cassert>
#include <algorithm>

namespace doudizhu {

DealSampler::DealSampler(uint64_t seed) : rng_(seed) {}

uint64_t DealSampler::next_rand() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 7;
    rng_ ^= rng_ << 17;
    return rng_;
}

void DealSampler::fisher_yates(std::vector<Rank>& v) {
    int n = static_cast<int>(v.size());
    for (int i = n - 1; i > 0; --i) {
        uint64_t r = next_rand();
        int j = static_cast<int>(r % static_cast<uint64_t>(i + 1));
        std::swap(v[i], v[j]);
    }
}

std::array<CardSet, NUM_PLAYERS> DealSampler::sample(
    int my_player,
    const CardSet& my_hand,
    const CardSet& played_cards,
    const int remaining[NUM_PLAYERS])
{
    // 未知牌 = 全副牌 - 我的牌 - 已出的牌
    CardSet unknown = CardSet::full_deck() - my_hand - played_cards;

    // 展开为点数列表
    std::vector<Rank> pool;
    pool.reserve(unknown.total());
    for (int r = 0; r < NUM_RANKS; ++r) {
        int c = unknown.count(static_cast<Rank>(r));
        for (int i = 0; i < c; ++i)
            pool.push_back(static_cast<Rank>(r));
    }

    // 随机打乱
    fisher_yates(pool);

    // 分配给其他玩家
    std::array<CardSet, NUM_PLAYERS> result;
    result[my_player] = my_hand;

    int offset = 0;
    for (int p = 0; p < NUM_PLAYERS; ++p) {
        if (p == my_player) continue;
        int n = remaining[p];
        CardSet hand;
        for (int i = 0; i < n && offset < static_cast<int>(pool.size()); ++i, ++offset)
            hand.add(pool[offset]);
        result[p] = hand;
    }
    return result;
}

} // namespace doudizhu
