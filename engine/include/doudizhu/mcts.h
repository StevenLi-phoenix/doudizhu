#pragma once
#include "game_state.h"
#include "sampler.h"
#include "alpha_beta.h"
#include <memory>
#include <vector>
#include <future>
#include <thread>
#include <unordered_map>
#include <chrono>

namespace doudizhu {

struct MCTSConfig {
    int    iterations           = 1'000'000;  // 迭代上限；实际由 time_limit 控制
    double exploration_c        = 1.4;
    int    exact_threshold      = 10;   // 总剩余牌 <= 此值时切换 Alpha-Beta
    int    playout_depth_limit  = 80;
    uint64_t seed               = 42;
    int      num_threads        = 1;
    std::chrono::milliseconds time_limit{0};  // 0 = 仅按 iterations 限制
};

struct MoveScore {
    Move   move;
    double win_rate;
    int    visits;
};

struct MCTSResult {
    Move   best_move;
    double win_rate;      // 当前玩家所在阵营的胜率
    int    total_iters;
    std::vector<MoveScore> all_moves;
};

class MCTSSearch {
public:
    explicit MCTSSearch(const MCTSConfig& cfg = {});

    // 暗牌搜索（my_player 只知道自己的牌）
    MCTSResult search(const GameState& visible_state,
                      int my_player,
                      const CardSet& played_cards);

    // 单独计算胜率（不选最优着法）
    double win_rate(const GameState& visible_state,
                    int my_player,
                    const CardSet& played_cards,
                    int samples = 2000);

private:
    struct Node {
        Move   move;
        int    visits     = 0;
        double total_val  = 0.0;
        std::vector<std::unique_ptr<Node>> children;
        Node*  parent     = nullptr;

        double ucb1(double C, int parent_visits) const;
        double avg_val() const {
            return visits ? total_val / visits : 0.0;
        }
    };

    Node* select(Node* root, GameState& state);
    void  expand(Node* node, const GameState& state);
    double simulate(GameState state); // playout，返回地主胜=+1, 农民胜=-1
    void  backprop(Node* node, double value);

    MCTSResult search_single_tree(const GameState& visible_state,
                                   int my_player,
                                   const CardSet& played_cards);

    MCTSConfig cfg_;
    DealSampler sampler_;
    AlphaBetaSearch ab_;
};

} // namespace doudizhu
