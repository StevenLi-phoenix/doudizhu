#pragma once
#include "card_set.h"
#include <cstdint>
#include <string>

namespace doudizhu {

enum MoveType : uint8_t {
    MOVE_PASS = 0,
    MOVE_SOLO,           // 单张
    MOVE_PAIR,           // 对子
    MOVE_TRIO,           // 三张
    MOVE_TRIO_SOLO,      // 三带一
    MOVE_TRIO_PAIR,      // 三带对
    MOVE_CHAIN_SOLO,     // 顺子 (>=5张连续单)
    MOVE_CHAIN_PAIR,     // 连对 (>=3对连续)
    MOVE_CHAIN_TRIO,     // 飞机（纯，>=2组三）
    MOVE_AIRPLANE_SOLO,  // 飞机带单
    MOVE_AIRPLANE_PAIR,  // 飞机带对
    MOVE_FOUR_TWO_SOLO,  // 四带二（两单）
    MOVE_FOUR_TWO_PAIR,  // 四带二（两对）
    MOVE_BOMB,           // 炸弹（四张）
    MOVE_ROCKET,         // 火箭（双王）
    NUM_MOVE_TYPES
};

struct Move {
    MoveType type       = MOVE_PASS;
    uint8_t  rank       = 0; // 主体最低点数（链牌为起始点）
    uint8_t  length     = 0; // 链牌长度（非链牌为1）
    uint8_t  kickers[5] = {};
    uint8_t  num_kickers = 0;

    bool is_pass()      const { return type == MOVE_PASS; }
    bool is_bomb_like() const { return type == MOVE_BOMB || type == MOVE_ROCKET; }

    // 是否能打败 other（假设出到台面上的牌）
    bool beats(const Move& other) const;

    // 把此出牌转换为 CardSet（从手牌中移除这些牌）
    CardSet to_card_set() const;

    // 紧凑编码（用于置换表）
    uint32_t encode() const;
    static Move decode(uint32_t code);

    std::string to_string() const;

    bool operator==(const Move& o) const;
    bool operator!=(const Move& o) const { return !(*this == o); }

    // 静态工厂方法
    static Move pass();
    static Move solo(Rank r);
    static Move pair(Rank r);
    static Move trio(Rank r);
    static Move trio_solo(Rank r, Rank kicker);
    static Move trio_pair(Rank r, Rank kicker_pair);
    static Move chain_solo(Rank start, int length);
    static Move chain_pair(Rank start, int length);
    static Move chain_trio(Rank start, int length);
    static Move bomb(Rank r);
    static Move rocket();
};

} // namespace doudizhu
