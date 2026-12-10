#pragma once
#include "card_set.h"
#include "move.h"
#include <vector>

namespace doudizhu {

class MoveGenerator {
public:
    // 自由出牌：枚举手牌中所有合法出牌（含 PASS）
    static void generate_all(const CardSet& hand, std::vector<Move>& out);

    // 接牌：必须打过 to_beat（或出炸弹/火箭），可以 PASS
    static void generate_responses(const CardSet& hand, const Move& to_beat,
                                   std::vector<Move>& out);

private:
    struct Run { int start; int len; };

    // 各类型生成器
    static void gen_solos(uint16_t has1, std::vector<Move>& out);
    static void gen_pairs(uint16_t has2, std::vector<Move>& out);
    static void gen_trios(const CardSet& hand, uint16_t has3,
                          uint16_t has1, uint16_t has2, std::vector<Move>& out);
    static void gen_chains_solo(uint16_t has1, std::vector<Move>& out);
    static void gen_chains_pair(uint16_t has2, std::vector<Move>& out);
    static void gen_airplanes(const CardSet& hand, uint16_t has3,
                              uint16_t has1, uint16_t has2, std::vector<Move>& out);
    static void gen_bombs(uint16_t has4, std::vector<Move>& out);
    static void gen_rocket(uint16_t has1, std::vector<Move>& out);
    static void gen_four_two(const CardSet& hand, uint16_t has4,
                             uint16_t has1, uint16_t has2, std::vector<Move>& out);

    // 在 bitmask 中找所有连续段，length >= min_len
    static void find_runs(uint16_t mask, int min_len, std::vector<Run>& out);

    // 枚举从 available 点数集合中选 n 个不同点数作 kicker
    // pairs=false: 选n个单，pairs=true: 选n个对
    static void enum_kickers(const CardSet& hand, uint16_t available,
                             int n, bool pairs,
                             std::vector<std::vector<uint8_t>>& out);

    // 接牌中生成同类型更高的出牌
    static void gen_higher(const CardSet& hand, const Move& to_beat,
                           std::vector<Move>& out);
};

} // namespace doudizhu
