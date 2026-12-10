#include "doudizhu/evaluator.h"
#include "doudizhu/move_gen.h"
#include <algorithm>
#include <unordered_map>

namespace doudizhu {

thread_local static std::unordered_map<uint64_t, int> s_eval_cache;

// Greedy hand decomposition: O(N_ranks) per call.
//
// Order: rocket → bomb → airplane chain → solo chain → pair chain →
//        remaining trios → remaining pairs → remaining singles.
//
// This gives a good-enough lower-bound estimate on minimum moves.
// It is intentionally NOT exact — exact DP is exponential and unusable
// inside AB search leaves.
static int find_best_run(uint16_t mask, int min_len, int& best_lo_out) {
    best_lo_out = -1;
    int best_len = 0;
    uint16_t mm = mask & CHAIN_ELIGIBLE_MASK;
    while (mm) {
        int lo = __builtin_ctz(mm);
        uint16_t sh = static_cast<uint16_t>(mm >> lo);
        int len = __builtin_ctz(static_cast<uint16_t>(~sh));
        if (len >= min_len && len > best_len) {
            best_len = len;
            best_lo_out = lo;
        }
        mm &= static_cast<uint16_t>(~(((1u << len) - 1u) << lo));
    }
    return best_len;
}

HandDecomposition Evaluator::decompose(const CardSet& hand) {
    HandDecomposition d;
    if (hand.empty()) return d;

    CardSet h = hand;

    // 1. Rocket
    if (h.count(RANK_SMALL_JOKER) >= 1 && h.count(RANK_BIG_JOKER) >= 1) {
        h.remove(RANK_SMALL_JOKER, 1);
        h.remove(RANK_BIG_JOKER, 1);
        d.num_moves++;
        d.has_rocket = true;
    }

    // 2. Bombs (4-of-a-kind, chain-ineligible ranks excluded already by mask)
    for (int r = RANK_3; r < static_cast<int>(RANK_SMALL_JOKER); ++r) {
        if (h.count(static_cast<Rank>(r)) >= 4) {
            h.remove(static_cast<Rank>(r), 4);
            d.num_moves++;
            d.num_bombs++;
        }
    }

    // 3. Airplane chains (consecutive trios, length >= 2), longest first
    while (true) {
        int lo;
        int len = find_best_run(h.has3(), 2, lo);
        if (lo < 0) break;
        for (int i = 0; i < len; ++i)
            h.remove(static_cast<Rank>(lo + i), 3);
        d.num_moves++;
        d.num_chains++;
    }

    // 4. Solo chains (consecutive singles, length >= 5), longest first
    while (true) {
        int lo;
        int len = find_best_run(h.has1(), 5, lo);
        if (lo < 0) break;
        for (int i = 0; i < len; ++i)
            h.remove(static_cast<Rank>(lo + i), 1);
        d.num_moves++;
        d.num_chains++;
    }

    // 5. Pair chains (consecutive pairs, length >= 3), longest first
    while (true) {
        int lo;
        int len = find_best_run(h.has2(), 3, lo);
        if (lo < 0) break;
        for (int i = 0; i < len; ++i)
            h.remove(static_cast<Rank>(lo + i), 2);
        d.num_moves++;
        d.num_chains++;
    }

    // 6. Remaining trios (single rank with >= 3 copies)
    for (int r = RANK_3; r < static_cast<int>(NUM_RANKS); ++r) {
        if (h.count(static_cast<Rank>(r)) >= 3) {
            h.remove(static_cast<Rank>(r), 3);
            d.num_moves++;
        }
    }

    // 7. Remaining pairs
    for (int r = RANK_3; r < static_cast<int>(NUM_RANKS); ++r) {
        if (h.count(static_cast<Rank>(r)) >= 2) {
            h.remove(static_cast<Rank>(r), 2);
            d.num_moves++;
        }
    }

    // 8. Remaining singles
    for (int r = RANK_3; r < static_cast<int>(NUM_RANKS); ++r) {
        if (h.count(static_cast<Rank>(r)) >= 1) {
            h.remove(static_cast<Rank>(r), 1);
            d.num_moves++;
            if (r < static_cast<int>(RANK_10)) d.num_solo_low++;
        }
    }

    return d;
}

int Evaluator::evaluate_hand(const CardSet& hand) {
    if (hand.empty()) return 2000;
    uint64_t key = hand.raw();
    auto it = s_eval_cache.find(key);
    if (it != s_eval_cache.end()) return it->second;
    HandDecomposition d = decompose(hand);
    int score = -d.num_moves * 100 + d.num_bombs * 500;
    if (d.has_rocket) score += 800;
    score += d.num_chains * 30 - d.num_solo_low * 50;
    s_eval_cache[key] = score;
    return score;
}

int Evaluator::evaluate_state(const GameState& state) {
    int landlord_score = evaluate_hand(state.hands[LANDLORD]);
    int peasant_score  = evaluate_hand(state.hands[PEASANT_1])
                       + evaluate_hand(state.hands[PEASANT_2]);
    int ctrl = (state.current_player == LANDLORD) ? 50 : -50;
    return landlord_score - peasant_score / 2 + ctrl;
}

bool Evaluator::can_win_immediately(const CardSet& hand, const Move& to_beat) {
    std::vector<Move> moves;
    if (to_beat.is_pass())
        MoveGenerator::generate_all(hand, moves);
    else
        MoveGenerator::generate_responses(hand, to_beat, moves);

    for (const auto& m : moves) {
        if (m.is_pass()) continue;
        CardSet used = m.to_card_set();
        if (used == hand) return true;
    }
    return false;
}

void Evaluator::clear_cache() { s_eval_cache.clear(); }

} // namespace doudizhu
