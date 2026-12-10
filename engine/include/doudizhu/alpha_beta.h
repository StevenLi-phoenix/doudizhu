#pragma once
#include "game_state.h"
#include "transposition.h"
#include "move_order.h"
#include <chrono>

namespace doudizhu {

struct ABConfig {
    int  max_depth    = 200;
    int  max_nodes    = 20'000'000;
    bool use_tt       = true;
    bool use_ordering = true;
    std::chrono::milliseconds time_limit{5000};
    size_t tt_size    = (1u << 22);   // 4M entries ~ 64 MB
};

struct ABResult {
    Move   best_move;
    int    value;       // WIN=+1000, LOSE=-1000, 中间值为启发评分
    int    nodes;
    int    depth_reached;
    double time_sec;
};

// 搜索返回值约定：+1000 = 地主赢，-1000 = 农民赢
constexpr int WIN_SCORE  = 1000;
constexpr int LOSE_SCORE = -1000;

class AlphaBetaSearch {
public:
    explicit AlphaBetaSearch(const ABConfig& cfg = {});

    // 完全信息搜索（所有手牌已知）
    ABResult search(const GameState& state);

    // 用于 MCTS rollout 的快速评估（有深度限制）
    int quick_evaluate(const GameState& state, int max_depth = 20);

    void clear_tt();

private:
    int alpha_beta(const GameState& state, int alpha, int beta, int depth);
    bool time_up() const;

    ABConfig cfg_;
    TranspositionTable tt_;
    MoveOrderer orderer_;

    int nodes_   = 0;
    bool abort_  = false;
    std::chrono::steady_clock::time_point t0_;
};

} // namespace doudizhu
