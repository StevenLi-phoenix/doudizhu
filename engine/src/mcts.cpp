#include "doudizhu/mcts.h"
#include "doudizhu/move_gen.h"
#include "doudizhu/evaluator.h"
#include <cmath>
#include <cassert>
#include <algorithm>
#include <future>
#include <thread>
#include <unordered_map>

namespace doudizhu {

thread_local static uint64_t tl_rng = 0x9E3779B97F4A7C15ULL;
static uint64_t local_rand() {
    tl_rng ^= tl_rng << 13; tl_rng ^= tl_rng >> 7; tl_rng ^= tl_rng << 17;
    return tl_rng;
}

MCTSSearch::MCTSSearch(const MCTSConfig& cfg)
    : cfg_(cfg), sampler_(cfg.seed),
      ab_(ABConfig{20, 100000, true, true, std::chrono::milliseconds(100), 1u << 16}) {
    tl_rng = cfg.seed;
}

double MCTSSearch::Node::ucb1(double C, int parent_visits) const {
    if (visits == 0) return 1e9;
    return avg_val() + C * std::sqrt(std::log(parent_visits) / visits);
}

// ---- MCTS 四个阶段 ----

MCTSSearch::Node* MCTSSearch::select(Node* root, GameState& state) {
    Node* node = root;
    while (!node->children.empty()) {
        // 值以地主视角存储（+1=地主赢 -1=农民赢）
        // 地主回合 maximize，农民回合 minimize（翻转 Q 值符号）
        const double sign = (state.current_player == LANDLORD) ? 1.0 : -1.0;
        Node* best = nullptr;
        double best_ucb = -1e18;
        for (auto& child : node->children) {
            double u;
            if (child->visits == 0) {
                u = 1e9;
            } else {
                double q = sign * child->avg_val();
                u = q + cfg_.exploration_c
                      * std::sqrt(std::log(node->visits) / child->visits);
            }
            if (u > best_ucb) {
                best_ucb = u;
                best     = child.get();
            }
        }
        state = state.apply(best->move);
        node  = best;
        if (state.is_terminal()) break;
    }
    return node;
}

void MCTSSearch::expand(Node* node, const GameState& state) {
    if (state.is_terminal()) return;

    std::vector<Move> moves;
    if (state.is_free_play())
        MoveGenerator::generate_all(state.hands[state.current_player], moves);
    else
        MoveGenerator::generate_responses(state.hands[state.current_player],
                                           state.last_move, moves);

    for (auto& m : moves) {
        auto child      = std::make_unique<Node>();
        child->move     = m;
        child->parent   = node;
        node->children.push_back(std::move(child));
    }
}

// 模拟（轻量 rollout）：返回 +1=地主赢, -1=农民赢
double MCTSSearch::simulate(GameState state) {
    // 残局精确求解
    int total_left = 0;
    for (int p = 0; p < NUM_PLAYERS; ++p)
        total_left += state.cards_remaining(p);
    if (total_left <= cfg_.exact_threshold) {
        int v = ab_.quick_evaluate(state, 30);
        return (v >= 0) ? 1.0 : -1.0;
    }

    // 评估函数引导 rollout：每步选让剩余手牌评分最高的出牌
    // 随机性来源于 IS-MCTS 的手牌采样（每次 iteration 的对手手牌不同）
    for (int step = 0; step < cfg_.playout_depth_limit; ++step) {
        if (state.is_terminal()) break;

        std::vector<Move> moves;
        if (state.is_free_play())
            MoveGenerator::generate_all(state.hands[state.current_player], moves);
        else
            MoveGenerator::generate_responses(state.hands[state.current_player],
                                               state.last_move, moves);

        Move chosen = Move::pass();
        const CardSet& hand = state.hands[state.current_player];

        // 1. 即胜检测
        for (auto& m : moves) {
            if (m.is_pass()) continue;
            if (m.to_card_set() == hand) { chosen = m; break; }
        }

        // 2. 贪心：选让剩余手牌 evaluate_hand 最高的出牌
        if (chosen.is_pass()) {
            int best_eval = std::numeric_limits<int>::min();
            for (auto& m : moves) {
                if (m.is_pass()) continue;
                CardSet remaining = hand - m.to_card_set();
                int ev = Evaluator::evaluate_hand(remaining);
                if (ev > best_eval) { best_eval = ev; chosen = m; }
            }
        }

        state = state.apply(chosen);
    }

    if (state.is_terminal())
        return (state.winner() == LANDLORD) ? 1.0 : -1.0;

    // 超出深度限制，静态估值
    int v = Evaluator::evaluate_state(state);
    return (v >= 0) ? 1.0 : -1.0;
}

void MCTSSearch::backprop(Node* node, double value) {
    while (node) {
        node->visits++;
        node->total_val += value;
        node = node->parent;
    }
}

MCTSResult MCTSSearch::search_single_tree(const GameState& visible_state,
                                           int my_player,
                                           const CardSet& played_cards) {
    int remaining[NUM_PLAYERS];
    for (int p = 0; p < NUM_PLAYERS; ++p)
        remaining[p] = visible_state.cards_remaining(p);

    auto root = std::make_unique<Node>();
    root->move = Move::pass();

    const bool has_time_limit = (cfg_.time_limit.count() > 0);
    const auto t0 = std::chrono::steady_clock::now();

    int actual_iters = 0;
    for (int iter = 0; iter < cfg_.iterations; ++iter) {
        // 每 32 次迭代检查一次时钟，避免 clock 调用开销
        if (has_time_limit && (iter & 31) == 0 && iter > 0) {
            if (std::chrono::steady_clock::now() - t0 >= cfg_.time_limit)
                break;
        }

        auto hands = sampler_.sample(my_player, visible_state.hands[my_player],
                                      played_cards, remaining);
        GameState state = visible_state;
        for (int p = 0; p < NUM_PLAYERS; ++p)
            state.hands[p] = hands[p];

        GameState sim_state = state;
        Node* node = select(root.get(), sim_state);

        if (!sim_state.is_terminal() && node->visits > 0) {
            expand(node, sim_state);
            if (!node->children.empty()) {
                node = node->children.front().get();
                sim_state = sim_state.apply(node->move);
            }
        }

        double value = simulate(sim_state);
        backprop(node, value);
        ++actual_iters;
    }

    MCTSResult result;
    result.total_iters = actual_iters;

    if (root->children.empty()) {
        result.best_move = Move::pass();
        result.win_rate  = 0.5;
        return result;
    }

    Node* best_child = nullptr;
    int   max_visits  = -1;
    for (auto& c : root->children) {
        result.all_moves.push_back({c->move, c->avg_val(), c->visits});
        if (c->visits > max_visits) {
            max_visits = c->visits;
            best_child = c.get();
        }
    }

    result.best_move = best_child->move;
    double raw = best_child->avg_val();
    result.win_rate = (my_player == LANDLORD) ? (raw + 1.0) / 2.0
                                              : (-raw + 1.0) / 2.0;
    return result;
}

MCTSResult MCTSSearch::search(const GameState& visible_state,
                               int my_player,
                               const CardSet& played_cards) {
    int n = cfg_.num_threads;
    const bool time_driven = (cfg_.time_limit.count() > 0);

    // 只有在每线程有足够工作量时才并行（时间驱动模式始终并行）
    if (n <= 1 || (!time_driven && cfg_.iterations / n < 50)) {
        return search_single_tree(visible_state, my_player, played_cards);
    }

    // 时间驱动模式：每个线程独立跑满 time_limit，不分割迭代数
    // 迭代数驱动模式：平均分配给各线程
    int iters_each = time_driven ? cfg_.iterations
                                 : (cfg_.iterations / n);
    std::vector<std::future<MCTSResult>> futures;
    futures.reserve(n);

    for (int t = 0; t < n; ++t) {
        MCTSConfig tc      = cfg_;
        tc.num_threads     = 1;
        tc.iterations      = time_driven
                           ? iters_each
                           : ((t < n - 1) ? iters_each
                              : (cfg_.iterations - iters_each * (n - 1)));
        tc.seed            = cfg_.seed ^ (static_cast<uint64_t>(t + 1) * 0x9E3779B97F4A7C15ULL);

        futures.push_back(std::async(std::launch::async,
            [tc, visible_state, my_player, played_cards]() {
                MCTSSearch ts(tc);
                return ts.search_single_tree(visible_state, my_player, played_cards);
            }
        ));
    }

    // Aggregate: sum visits and weighted values per move
    std::unordered_map<uint32_t, std::pair<double, int>> agg; // enc -> {total_val, visits}
    std::unordered_map<uint32_t, Move> enc_to_move;

    for (auto& f : futures) {
        MCTSResult r = f.get();
        for (auto& ms : r.all_moves) {
            uint32_t enc        = ms.move.encode();
            agg[enc].first     += ms.win_rate * ms.visits;  // avg_val * visits
            agg[enc].second    += ms.visits;
            enc_to_move[enc]    = ms.move;
        }
    }

    MCTSResult result;
    result.total_iters = cfg_.iterations;

    if (agg.empty()) {
        result.best_move = Move::pass();
        result.win_rate  = 0.5;
        return result;
    }

    uint32_t best_enc  = 0;
    int      max_vis   = -1;
    for (auto& [enc, p] : agg) {
        auto [tv, vis] = p;
        double avg = (vis > 0) ? tv / vis : 0.0;
        result.all_moves.push_back({enc_to_move[enc], avg, vis});
        if (vis > max_vis) {
            max_vis  = vis;
            best_enc = enc;
        }
    }

    result.best_move = enc_to_move[best_enc];
    auto [best_tv, best_vis] = agg[best_enc];
    double raw = (best_vis > 0) ? best_tv / best_vis : 0.0;
    result.win_rate = (my_player == LANDLORD) ? (raw + 1.0) / 2.0
                                              : (-raw + 1.0) / 2.0;
    return result;
}

double MCTSSearch::win_rate(const GameState& visible_state,
                             int my_player,
                             const CardSet& played_cards,
                             int samples) {
    MCTSConfig tmp_cfg = cfg_;
    tmp_cfg.iterations = samples;
    MCTSSearch tmp(tmp_cfg);
    auto r = tmp.search(visible_state, my_player, played_cards);
    return r.win_rate;
}

} // namespace doudizhu
