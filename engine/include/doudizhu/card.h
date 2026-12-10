#pragma once
#include <cstdint>
#include <string_view>

namespace doudizhu {

// 点数：3=0, 4=1, ..., K=10, A=11, 2=12, 小王=13, 大王=14
enum Rank : uint8_t {
    RANK_3 = 0, RANK_4, RANK_5, RANK_6, RANK_7,
    RANK_8, RANK_9, RANK_10, RANK_J, RANK_Q,
    RANK_K, RANK_A, RANK_2,
    RANK_SMALL_JOKER,
    RANK_BIG_JOKER,
    NUM_RANKS = 15
};

enum Suit : uint8_t {
    SPADE = 0, HEART, DIAMOND, CLUB, JOKER_SUIT
};

// 顺子最高点数（A=11，顺子中2和王不能用）
constexpr int CHAIN_MAX_RANK = static_cast<int>(RANK_A);
constexpr uint16_t CHAIN_ELIGIBLE_MASK = 0x0FFF; // bits 0..11 (3~A)

constexpr int NUM_CARDS    = 54;
constexpr int LANDLORD     = 0;
constexpr int PEASANT_1    = 1;
constexpr int PEASANT_2    = 2;
constexpr int NUM_PLAYERS  = 3;

// 每个点数最多几张（王只有1张）
constexpr int MAX_COUNT_NORMAL = 4;
constexpr int MAX_COUNT_JOKER  = 1;

// 点数名称（调试用）
inline const std::string_view RANK_NAMES[] = {
    "3","4","5","6","7","8","9","10","J","Q","K","A","2","SJ","BJ"
};

} // namespace doudizhu
