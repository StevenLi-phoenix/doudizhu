#pragma once
#include "alpha_beta.h"
#include "mcts.h"
#include <string>

namespace doudizhu {

enum class EngineMode { PERFECT, IMPERFECT, AUTO };

struct EngineConfig {
    EngineMode mode = EngineMode::AUTO;
    ABConfig   ab;
    MCTSConfig mcts;
};

struct EngineResult {
    Move   best_move;
    double win_rate;
    double time_sec;
    std::vector<MoveScore> all_moves;
};

class Engine {
public:
    explicit Engine(const EngineConfig& cfg = {});

    // 完全信息搜索（所有手牌已知）
    EngineResult search_perfect(const GameState& state);

    // 不完全信息搜索（只知道自己的牌 + 已出的牌）
    EngineResult search_imperfect(const GameState& visible_state,
                                  int my_player,
                                  const CardSet& played_cards);

    // 计算胜率（暗牌模式）
    double win_rate(const GameState& visible_state,
                    int my_player,
                    const CardSet& played_cards,
                    int samples = 2000);

private:
    EngineConfig cfg_;
    AlphaBetaSearch ab_;
    MCTSSearch mcts_;
};

} // namespace doudizhu
