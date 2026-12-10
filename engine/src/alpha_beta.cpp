#include "doudizhu/alpha_beta.h"
#include "doudizhu/move_gen.h"
#include "doudizhu/evaluator.h"
#include <algorithm>

namespace doudizhu {

AlphaBetaSearch::AlphaBetaSearch(const ABConfig& cfg)
    : cfg_(cfg), tt_(cfg.use_tt ? cfg.tt_size : 1) {}

bool AlphaBetaSearch::time_up() const {
    auto elapsed = std::chrono::steady_clock::now() - t0_;
    return elapsed >= cfg_.time_limit;
}

// 主搜索：地主 maximize (+1000), 农民 minimize (-1000)
int AlphaBetaSearch::alpha_beta(const GameState& state, int alpha, int beta,
                                  int depth) {
    if (abort_) return 0;
    ++nodes_;
    if (nodes_ > cfg_.max_nodes || time_up()) {
        abort_ = true;
        return 0;
    }

    // 终局
    if (state.is_terminal()) {
        return (state.winner() == LANDLORD) ? WIN_SCORE : LOSE_SCORE;
    }

    // 深度限制时静态评估
    if (depth <= 0) {
        return Evaluator::evaluate_state(state);
    }

    // Immediate win: if current player can clear hand in one move, result is determined
    if (!state.is_terminal()) {
        if (Evaluator::can_win_immediately(state.hands[state.current_player],
                                           state.last_move)) {
            return (state.current_player == LANDLORD) ? WIN_SCORE : LOSE_SCORE;
        }
    }

    // Reverse futility: at very shallow depth, static eval far from window -> prune
    if (depth <= 2 && !state.is_terminal()) {
        int sv = Evaluator::evaluate_state(state);
        constexpr int FUT = 200;
        if (state.current_player == LANDLORD && sv - FUT >= beta)  return sv;
        if (state.current_player != LANDLORD && sv + FUT <= alpha) return sv;
    }

    // 置换表查找
    uint64_t hash = state.hash();
    uint32_t tt_best = 0;
    int tt_val = 0;
    if (cfg_.use_tt && tt_.probe(hash, depth, alpha, beta, tt_val, tt_best))
        return tt_val;

    // 生成合法着法
    std::vector<Move> moves;
    if (state.is_free_play())
        MoveGenerator::generate_all(state.hands[state.current_player], moves);
    else
        MoveGenerator::generate_responses(state.hands[state.current_player],
                                           state.last_move, moves);

    // 着法排序
    if (cfg_.use_ordering)
        orderer_.sort(moves, depth, tt_best, state.current_player);

    bool is_maximizing = (state.current_player == LANDLORD);
    int best_val = is_maximizing ? (alpha - 1) : (beta + 1);
    uint32_t best_enc = 0;
    TTFlag flag = is_maximizing ? TT_UPPER : TT_LOWER;

    for (const auto& m : moves) {
        GameState next = state.apply(m);
        int val = alpha_beta(next, alpha, beta, depth - 1);
        if (abort_) return 0;

        if (is_maximizing) {
            if (val > best_val) {
                best_val = val;
                best_enc = m.encode();
            }
            if (val > alpha) {
                alpha = val;
                flag = TT_EXACT;
            }
            if (alpha >= beta) {
                // beta 截断
                orderer_.update_killer(m, depth);
                orderer_.update_history(m, state.current_player, depth);
                if (cfg_.use_tt)
                    tt_.store(hash, val, depth, TT_LOWER, m.encode());
                return val;
            }
        } else {
            if (val < best_val) {
                best_val = val;
                best_enc = m.encode();
            }
            if (val < beta) {
                beta = val;
                flag = TT_EXACT;
            }
            if (alpha >= beta) {
                orderer_.update_killer(m, depth);
                orderer_.update_history(m, state.current_player, depth);
                if (cfg_.use_tt)
                    tt_.store(hash, val, depth, TT_UPPER, m.encode());
                return val;
            }
        }
    }

    if (cfg_.use_tt)
        tt_.store(hash, best_val, depth, flag, best_enc);
    return best_val;
}

ABResult AlphaBetaSearch::search(const GameState& state) {
    t0_     = std::chrono::steady_clock::now();
    nodes_  = 0;
    abort_  = false;
    Evaluator::clear_cache();
    orderer_.clear();

    ABResult result;
    result.best_move = Move::pass();
    result.value     = 0;

    std::vector<Move> root_moves;
    if (state.is_free_play())
        MoveGenerator::generate_all(state.hands[state.current_player], root_moves);
    else
        MoveGenerator::generate_responses(state.hands[state.current_player],
                                           state.last_move, root_moves);

    if (root_moves.empty()) return result;

    // 迭代加深
    for (int depth = 1; depth <= cfg_.max_depth && !abort_; ++depth) {
        int alpha = LOSE_SCORE - 1, beta = WIN_SCORE + 1;
        int best_val = (state.current_player == LANDLORD) ? (alpha - 1) : (beta + 1);
        Move best_move = root_moves.front();

        if (cfg_.use_ordering)
            orderer_.sort(root_moves, depth, 0, state.current_player);

        bool is_max = (state.current_player == LANDLORD);
        for (const auto& m : root_moves) {
            GameState next = state.apply(m);
            int val = alpha_beta(next, alpha, beta, depth - 1);
            if (abort_) break;
            if (is_max ? (val > best_val) : (val < best_val)) {
                best_val  = val;
                best_move = m;
            }
            if (is_max) alpha = std::max(alpha, val);
            else        beta  = std::min(beta, val);
        }

        if (!abort_) {
            result.best_move    = best_move;
            result.value        = best_val;
            result.depth_reached = depth;
            // 提前找到确定胜/负，停止迭代
            if (best_val == WIN_SCORE || best_val == LOSE_SCORE) break;
        }
    }

    auto elapsed = std::chrono::steady_clock::now() - t0_;
    result.nodes    = nodes_;
    result.time_sec = std::chrono::duration<double>(elapsed).count();
    return result;
}

int AlphaBetaSearch::quick_evaluate(const GameState& state, int max_depth) {
    ABConfig tmp_cfg = cfg_;
    tmp_cfg.max_depth = max_depth;
    tmp_cfg.max_nodes = 100000;
    tmp_cfg.time_limit = std::chrono::milliseconds(200);

    t0_    = std::chrono::steady_clock::now();
    nodes_ = 0;
    abort_ = false;
    return alpha_beta(state, LOSE_SCORE - 1, WIN_SCORE + 1, max_depth);
}

void AlphaBetaSearch::clear_tt() {
    tt_.clear();
    orderer_.clear();
}

} // namespace doudizhu
