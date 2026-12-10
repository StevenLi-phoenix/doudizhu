#include "doudizhu/move_gen.h"
#include <algorithm>
#include <cassert>
#include <functional>

namespace doudizhu {

// ---- 工具：找连续段 ----

void MoveGenerator::find_runs(uint16_t mask, int min_len, std::vector<Run>& out) {
    // 只考虑顺子合法范围 bits 0..11 (3~A)
    mask &= CHAIN_ELIGIBLE_MASK;
    while (mask) {
        int lo = __builtin_ctz(mask);
        // 从 lo 开始数连续 1 的个数
        uint16_t shifted = mask >> lo;
        int len = __builtin_ctz(static_cast<uint16_t>(~shifted));
        if (len >= min_len)
            out.push_back({lo, len});
        // 清除本段
        mask &= ~(((1u << len) - 1u) << lo);
    }
}

// ---- kicker 枚举 ----

void MoveGenerator::enum_kickers(const CardSet& hand, uint16_t available,
                                  int n, bool pairs,
                                  std::vector<std::vector<uint8_t>>& out) {
    // available: 可作 kicker 的点数掩码（已去掉主体点数）
    std::vector<uint8_t> candidates;
    for (int r = 0; r < NUM_RANKS; ++r) {
        if (!(available & (1u << r))) continue;
        int need = pairs ? 2 : 1;
        if (hand.count(static_cast<Rank>(r)) >= need)
            candidates.push_back(static_cast<uint8_t>(r));
    }
    // 组合枚举
    if (n == 1) {
        for (uint8_t c : candidates)
            out.push_back({c});
    } else if (n == 2) {
        for (int i = 0; i < static_cast<int>(candidates.size()); ++i)
            for (int j = i + 1; j < static_cast<int>(candidates.size()); ++j)
                out.push_back({candidates[i], candidates[j]});
    } else {
        // 递归（实际中 n<=2，此处留扩展）
        std::vector<uint8_t> cur;
        std::function<void(int)> dfs = [&](int start) {
            if (static_cast<int>(cur.size()) == n) {
                out.push_back(cur);
                return;
            }
            for (int i = start; i < static_cast<int>(candidates.size()); ++i) {
                cur.push_back(candidates[i]);
                dfs(i + 1);
                cur.pop_back();
            }
        };
        dfs(0);
    }
}

// ---- 各类型生成 ----

void MoveGenerator::gen_solos(uint16_t has1, std::vector<Move>& out) {
    uint16_t m = has1;
    while (m) {
        int r = __builtin_ctz(m);
        out.push_back(Move::solo(static_cast<Rank>(r)));
        m &= m - 1;
    }
}

void MoveGenerator::gen_pairs(uint16_t has2, std::vector<Move>& out) {
    uint16_t m = has2;
    while (m) {
        int r = __builtin_ctz(m);
        out.push_back(Move::pair(static_cast<Rank>(r)));
        m &= m - 1;
    }
}

void MoveGenerator::gen_trios(const CardSet& /*hand*/, uint16_t has3,
                               uint16_t has1, uint16_t has2,
                               std::vector<Move>& out) {
    uint16_t m = has3;
    while (m) {
        int r = __builtin_ctz(m);
        auto rr = static_cast<Rank>(r);
        out.push_back(Move::trio(rr));

        // 三带一
        uint16_t avail_s = has1 & ~(1u << r);
        uint16_t ms = avail_s;
        while (ms) {
            int kr = __builtin_ctz(ms);
            Move mv;
            mv.type        = MOVE_TRIO_SOLO;
            mv.rank        = static_cast<uint8_t>(r);
            mv.length      = 1;
            mv.kickers[0]  = static_cast<uint8_t>(kr);
            mv.num_kickers = 1;
            out.push_back(mv);
            ms &= ms - 1;
        }

        // 三带对
        uint16_t avail_p = has2 & ~(1u << r);
        uint16_t mp = avail_p;
        while (mp) {
            int kr = __builtin_ctz(mp);
            Move mv;
            mv.type        = MOVE_TRIO_PAIR;
            mv.rank        = static_cast<uint8_t>(r);
            mv.length      = 1;
            mv.kickers[0]  = static_cast<uint8_t>(kr);
            mv.num_kickers = 1;
            out.push_back(mv);
            mp &= mp - 1;
        }
        m &= m - 1;
    }
}

void MoveGenerator::gen_chains_solo(uint16_t has1, std::vector<Move>& out) {
    std::vector<Run> runs;
    find_runs(has1, 5, runs);
    for (auto& run : runs)
        for (int len = 5; len <= run.len; ++len)
            for (int start = run.start; start + len - 1 < run.start + run.len; ++start)
                out.push_back(Move::chain_solo(static_cast<Rank>(start), len));
}

void MoveGenerator::gen_chains_pair(uint16_t has2, std::vector<Move>& out) {
    std::vector<Run> runs;
    find_runs(has2, 3, runs);
    for (auto& run : runs)
        for (int len = 3; len <= run.len; ++len)
            for (int start = run.start; start + len - 1 < run.start + run.len; ++start)
                out.push_back(Move::chain_pair(static_cast<Rank>(start), len));
}

void MoveGenerator::gen_airplanes(const CardSet& hand, uint16_t has3,
                                   uint16_t has1, uint16_t has2,
                                   std::vector<Move>& out) {
    std::vector<Run> runs;
    find_runs(has3, 2, runs);
    for (auto& run : runs) {
        for (int len = 2; len <= run.len; ++len) {
            for (int start = run.start; start + len - 1 < run.start + run.len; ++start) {
                // 纯飞机
                out.push_back(Move::chain_trio(static_cast<Rank>(start), len));

                // 飞机体的点数掩码
                uint16_t body_mask = 0;
                for (int i = 0; i < len; ++i)
                    body_mask |= (1u << (start + i));

                // 飞机带单
                {
                    uint16_t avail = has1 & ~body_mask;
                    std::vector<std::vector<uint8_t>> kicker_sets;
                    enum_kickers(hand, avail, len, false, kicker_sets);
                    for (auto& ks : kicker_sets) {
                        Move mv;
                        mv.type   = MOVE_AIRPLANE_SOLO;
                        mv.rank   = static_cast<uint8_t>(start);
                        mv.length = static_cast<uint8_t>(len);
                        mv.num_kickers = static_cast<uint8_t>(ks.size());
                        for (int i = 0; i < static_cast<int>(ks.size()); ++i)
                            mv.kickers[i] = ks[i];
                        out.push_back(mv);
                    }
                }

                // 飞机带对
                {
                    uint16_t avail = has2 & ~body_mask;
                    std::vector<std::vector<uint8_t>> kicker_sets;
                    enum_kickers(hand, avail, len, true, kicker_sets);
                    for (auto& ks : kicker_sets) {
                        Move mv;
                        mv.type   = MOVE_AIRPLANE_PAIR;
                        mv.rank   = static_cast<uint8_t>(start);
                        mv.length = static_cast<uint8_t>(len);
                        mv.num_kickers = static_cast<uint8_t>(ks.size());
                        for (int i = 0; i < static_cast<int>(ks.size()); ++i)
                            mv.kickers[i] = ks[i];
                        out.push_back(mv);
                    }
                }
            }
        }
    }
}

void MoveGenerator::gen_bombs(uint16_t has4, std::vector<Move>& out) {
    uint16_t m = has4;
    while (m) {
        int r = __builtin_ctz(m);
        out.push_back(Move::bomb(static_cast<Rank>(r)));
        m &= m - 1;
    }
}

void MoveGenerator::gen_rocket(uint16_t has1, std::vector<Move>& out) {
    if ((has1 >> RANK_SMALL_JOKER) & 1 && (has1 >> RANK_BIG_JOKER) & 1)
        out.push_back(Move::rocket());
}

void MoveGenerator::gen_four_two(const CardSet& hand, uint16_t has4,
                                  uint16_t has1, uint16_t has2,
                                  std::vector<Move>& out) {
    uint16_t m = has4;
    while (m) {
        int r = __builtin_ctz(m);
        uint16_t avail_s = has1 & ~(1u << r);
        uint16_t avail_p = has2 & ~(1u << r);

        // 四带两单
        {
            std::vector<std::vector<uint8_t>> ks;
            enum_kickers(hand, avail_s, 2, false, ks);
            for (auto& kk : ks) {
                Move mv;
                mv.type        = MOVE_FOUR_TWO_SOLO;
                mv.rank        = static_cast<uint8_t>(r);
                mv.length      = 1;
                mv.num_kickers = 2;
                mv.kickers[0]  = kk[0];
                mv.kickers[1]  = kk[1];
                out.push_back(mv);
            }
        }

        // 四带两对
        {
            std::vector<std::vector<uint8_t>> ks;
            enum_kickers(hand, avail_p, 2, true, ks);
            for (auto& kk : ks) {
                Move mv;
                mv.type        = MOVE_FOUR_TWO_PAIR;
                mv.rank        = static_cast<uint8_t>(r);
                mv.length      = 1;
                mv.num_kickers = 2;
                mv.kickers[0]  = kk[0];
                mv.kickers[1]  = kk[1];
                out.push_back(mv);
            }
        }
        m &= m - 1;
    }
}

// ---- 公共接口 ----

void MoveGenerator::generate_all(const CardSet& hand, std::vector<Move>& out) {
    out.clear();
    if (hand.empty()) return;

    uint16_t h1 = hand.has1();
    uint16_t h2 = hand.has2();
    uint16_t h3 = hand.has3();
    uint16_t h4 = hand.has4();

    gen_solos(h1, out);
    gen_pairs(h2, out);
    gen_trios(hand, h3, h1, h2, out);
    gen_chains_solo(h1, out);
    gen_chains_pair(h2, out);
    gen_airplanes(hand, h3, h1, h2, out);
    gen_bombs(h4, out);
    gen_rocket(h1, out);
    gen_four_two(hand, h4, h1, h2, out);
}

void MoveGenerator::gen_higher(const CardSet& hand, const Move& to_beat,
                                std::vector<Move>& out) {
    uint16_t h1 = hand.has1();
    uint16_t h2 = hand.has2();
    uint16_t h3 = hand.has3();

    int r_min = static_cast<int>(to_beat.rank) + 1;

    switch (to_beat.type) {
        case MOVE_SOLO:
            for (int r = r_min; r < NUM_RANKS; ++r)
                if ((h1 >> r) & 1)
                    out.push_back(Move::solo(static_cast<Rank>(r)));
            break;
        case MOVE_PAIR:
            for (int r = r_min; r < NUM_RANKS; ++r)
                if ((h2 >> r) & 1)
                    out.push_back(Move::pair(static_cast<Rank>(r)));
            break;
        case MOVE_TRIO:
            for (int r = r_min; r < NUM_RANKS; ++r)
                if ((h3 >> r) & 1)
                    out.push_back(Move::trio(static_cast<Rank>(r)));
            break;
        case MOVE_TRIO_SOLO: {
            for (int r = r_min; r < NUM_RANKS; ++r) {
                if (!((h3 >> r) & 1)) continue;
                uint16_t avail = h1 & ~(1u << r);
                uint16_t mm = avail;
                while (mm) {
                    int kr = __builtin_ctz(mm);
                    Move mv;
                    mv.type        = MOVE_TRIO_SOLO;
                    mv.rank        = static_cast<uint8_t>(r);
                    mv.length      = 1;
                    mv.kickers[0]  = static_cast<uint8_t>(kr);
                    mv.num_kickers = 1;
                    out.push_back(mv);
                    mm &= mm - 1;
                }
            }
            break;
        }
        case MOVE_TRIO_PAIR: {
            for (int r = r_min; r < NUM_RANKS; ++r) {
                if (!((h3 >> r) & 1)) continue;
                uint16_t avail = h2 & ~(1u << r);
                uint16_t mm = avail;
                while (mm) {
                    int kr = __builtin_ctz(mm);
                    Move mv;
                    mv.type        = MOVE_TRIO_PAIR;
                    mv.rank        = static_cast<uint8_t>(r);
                    mv.length      = 1;
                    mv.kickers[0]  = static_cast<uint8_t>(kr);
                    mv.num_kickers = 1;
                    out.push_back(mv);
                    mm &= mm - 1;
                }
            }
            break;
        }
        case MOVE_CHAIN_SOLO: {
            int len = to_beat.length;
            // 找所有同等长度、更高起始点的顺子
            for (int start = r_min; start + len - 1 <= CHAIN_MAX_RANK; ++start) {
                // 检查 start..start+len-1 是否都 >= 1 张
                bool ok = true;
                for (int i = 0; i < len; ++i)
                    if (!((h1 >> (start + i)) & 1)) { ok = false; break; }
                if (ok)
                    out.push_back(Move::chain_solo(static_cast<Rank>(start), len));
            }
            break;
        }
        case MOVE_CHAIN_PAIR: {
            int len = to_beat.length;
            for (int start = r_min; start + len - 1 <= CHAIN_MAX_RANK; ++start) {
                bool ok = true;
                for (int i = 0; i < len; ++i)
                    if (!((h2 >> (start + i)) & 1)) { ok = false; break; }
                if (ok)
                    out.push_back(Move::chain_pair(static_cast<Rank>(start), len));
            }
            break;
        }
        case MOVE_CHAIN_TRIO: {
            int len = to_beat.length;
            for (int start = r_min; start + len - 1 <= CHAIN_MAX_RANK; ++start) {
                bool ok = true;
                for (int i = 0; i < len; ++i)
                    if (!((h3 >> (start + i)) & 1)) { ok = false; break; }
                if (ok)
                    out.push_back(Move::chain_trio(static_cast<Rank>(start), len));
            }
            break;
        }
        case MOVE_AIRPLANE_SOLO: {
            int len = to_beat.length;
            for (int start = r_min; start + len - 1 <= CHAIN_MAX_RANK; ++start) {
                bool ok = true;
                for (int i = 0; i < len; ++i)
                    if (!((h3 >> (start + i)) & 1)) { ok = false; break; }
                if (!ok) continue;
                uint16_t body_mask = 0;
                for (int i = 0; i < len; ++i) body_mask |= (1u << (start + i));
                uint16_t avail = h1 & ~body_mask;
                std::vector<std::vector<uint8_t>> ks;
                CardSet tmp_hand = hand;
                // 临时移除飞机体
                for (int i = 0; i < len; ++i)
                    tmp_hand.remove(static_cast<Rank>(start + i), 3);
                enum_kickers(tmp_hand, avail, len, false, ks);
                for (auto& kk : ks) {
                    Move mv;
                    mv.type   = MOVE_AIRPLANE_SOLO;
                    mv.rank   = static_cast<uint8_t>(start);
                    mv.length = static_cast<uint8_t>(len);
                    mv.num_kickers = static_cast<uint8_t>(kk.size());
                    for (int i = 0; i < static_cast<int>(kk.size()); ++i)
                        mv.kickers[i] = kk[i];
                    out.push_back(mv);
                }
            }
            break;
        }
        case MOVE_AIRPLANE_PAIR: {
            int len = to_beat.length;
            for (int start = r_min; start + len - 1 <= CHAIN_MAX_RANK; ++start) {
                bool ok = true;
                for (int i = 0; i < len; ++i)
                    if (!((h3 >> (start + i)) & 1)) { ok = false; break; }
                if (!ok) continue;
                uint16_t body_mask = 0;
                for (int i = 0; i < len; ++i) body_mask |= (1u << (start + i));
                uint16_t avail = h2 & ~body_mask;
                std::vector<std::vector<uint8_t>> ks;
                CardSet tmp_hand = hand;
                for (int i = 0; i < len; ++i)
                    tmp_hand.remove(static_cast<Rank>(start + i), 3);
                enum_kickers(tmp_hand, avail, len, true, ks);
                for (auto& kk : ks) {
                    Move mv;
                    mv.type   = MOVE_AIRPLANE_PAIR;
                    mv.rank   = static_cast<uint8_t>(start);
                    mv.length = static_cast<uint8_t>(len);
                    mv.num_kickers = static_cast<uint8_t>(kk.size());
                    for (int i = 0; i < static_cast<int>(kk.size()); ++i)
                        mv.kickers[i] = kk[i];
                    out.push_back(mv);
                }
            }
            break;
        }
        case MOVE_FOUR_TWO_SOLO: {
            uint16_t h4 = hand.has4();
            for (int r = r_min; r < static_cast<int>(RANK_SMALL_JOKER); ++r) {
                if (!((h4 >> r) & 1)) continue;
                uint16_t avail = h1 & ~(1u << r);
                std::vector<std::vector<uint8_t>> ks;
                enum_kickers(hand, avail, 2, false, ks);
                for (auto& kk : ks) {
                    Move mv;
                    mv.type        = MOVE_FOUR_TWO_SOLO;
                    mv.rank        = static_cast<uint8_t>(r);
                    mv.length      = 1;
                    mv.num_kickers = 2;
                    mv.kickers[0]  = kk[0]; mv.kickers[1] = kk[1];
                    out.push_back(mv);
                }
            }
            break;
        }
        case MOVE_FOUR_TWO_PAIR: {
            uint16_t h4 = hand.has4();
            for (int r = r_min; r < static_cast<int>(RANK_SMALL_JOKER); ++r) {
                if (!((h4 >> r) & 1)) continue;
                uint16_t avail = h2 & ~(1u << r);
                std::vector<std::vector<uint8_t>> ks;
                enum_kickers(hand, avail, 2, true, ks);
                for (auto& kk : ks) {
                    Move mv;
                    mv.type        = MOVE_FOUR_TWO_PAIR;
                    mv.rank        = static_cast<uint8_t>(r);
                    mv.length      = 1;
                    mv.num_kickers = 2;
                    mv.kickers[0]  = kk[0]; mv.kickers[1] = kk[1];
                    out.push_back(mv);
                }
            }
            break;
        }
        case MOVE_BOMB: {
            uint16_t h4 = hand.has4();
            for (int r = r_min; r < static_cast<int>(RANK_SMALL_JOKER); ++r)
                if ((h4 >> r) & 1)
                    out.push_back(Move::bomb(static_cast<Rank>(r)));
            break;
        }
        default: break;
    }
}

void MoveGenerator::generate_responses(const CardSet& hand, const Move& to_beat,
                                        std::vector<Move>& out) {
    out.clear();
    out.push_back(Move::pass()); // 总是可以 PASS

    // 同类型更大的出牌
    gen_higher(hand, to_beat, out);

    // 炸弹和火箭（任何情况下都可以出，除非台面已经是炸弹则只能更大炸弹或火箭）
    if (to_beat.type != MOVE_BOMB && to_beat.type != MOVE_ROCKET) {
        gen_bombs(hand.has4(), out);
        gen_rocket(hand.has1(), out);
    } else if (to_beat.type == MOVE_BOMB) {
        // 更大的炸弹
        uint16_t h4 = hand.has4();
        for (int r = static_cast<int>(to_beat.rank) + 1;
             r < static_cast<int>(RANK_SMALL_JOKER); ++r)
            if ((h4 >> r) & 1)
                out.push_back(Move::bomb(static_cast<Rank>(r)));
        // 火箭
        gen_rocket(hand.has1(), out);
    }
    // 火箭无法被打
}

} // namespace doudizhu
