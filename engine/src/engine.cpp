#include "doudizhu/engine.h"
#include "doudizhu/evaluator.h"
#include "doudizhu/move_gen.h"
#include <algorithm>
#include <chrono>

namespace doudizhu {

// Convert a landlord-perspective static-eval score to win rate for `player`.
static double scoreToWinRate(int v, int player) {
    if (v >= WIN_SCORE)  return (player == LANDLORD) ? 1.0 : 0.0;
    if (v <= LOSE_SCORE) return (player == LANDLORD) ? 0.0 : 1.0;
    // Normalise to [-1,1] using ±2000 as the expected max static-eval range.
    double norm = std::max(-1.0, std::min(1.0, v / 2000.0));
    return (player == LANDLORD) ? (norm + 1.0) / 2.0 : (1.0 - norm) / 2.0;
}

Engine::Engine(const EngineConfig& cfg)
    : cfg_(cfg), ab_(cfg.ab), mcts_(cfg.mcts) {}

EngineResult Engine::search_perfect(const GameState& state) {
    auto t0 = std::chrono::steady_clock::now();
    auto ab_result = ab_.search(state);
    auto elapsed   = std::chrono::steady_clock::now() - t0;

    EngineResult r;
    r.best_move = ab_result.best_move;
    r.win_rate  = (ab_result.value == WIN_SCORE) ? 1.0
               : (ab_result.value == LOSE_SCORE) ? 0.0
               : 0.5;
    r.time_sec  = std::chrono::duration<double>(elapsed).count();

    // Enumerate all root moves and score with quick static eval so the caller
    // can display alternative moves with approximate win rates.
    std::vector<Move> moves;
    if (state.is_free_play())
        MoveGenerator::generate_all(state.hands[state.current_player], moves);
    else
        MoveGenerator::generate_responses(state.hands[state.current_player],
                                          state.last_move, moves);

    const int cp = state.current_player;
    for (auto& mv : moves) {
        GameState next = state.apply(mv);
        int v;
        if (next.is_terminal())
            v = (next.winner() == LANDLORD) ? WIN_SCORE : LOSE_SCORE;
        else
            v = Evaluator::evaluate_state(next);
        r.all_moves.push_back({mv, scoreToWinRate(v, cp), 1});
    }

    return r;
}

EngineResult Engine::search_imperfect(const GameState& visible_state,
                                       int my_player,
                                       const CardSet& played_cards) {
    auto t0      = std::chrono::steady_clock::now();
    auto mcts_r  = mcts_.search(visible_state, my_player, played_cards);
    auto elapsed = std::chrono::steady_clock::now() - t0;

    EngineResult r;
    r.best_move = mcts_r.best_move;
    r.win_rate  = mcts_r.win_rate;
    r.all_moves = mcts_r.all_moves;
    r.time_sec  = std::chrono::duration<double>(elapsed).count();
    return r;
}

double Engine::win_rate(const GameState& visible_state,
                         int my_player,
                         const CardSet& played_cards,
                         int samples) {
    return mcts_.win_rate(visible_state, my_player, played_cards, samples);
}

} // namespace doudizhu
