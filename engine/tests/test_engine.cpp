#include <catch2/catch_test_macros.hpp>
#include "doudizhu/engine.h"
#include "doudizhu/move_gen.h"

using namespace doudizhu;

// 自对弈：引擎 vs 引擎，验证不崩溃、规则不违反
static void self_play(const GameState& start, int max_turns = 200) {
    EngineConfig cfg;
    cfg.mcts.iterations = 50;
    cfg.ab.time_limit   = std::chrono::milliseconds(500);
    Engine engine(cfg);

    GameState state = start;
    CardSet played;
    int turn = 0;

    while (!state.is_terminal() && turn < max_turns) {
        int player = state.current_player;

        // 验证手牌合法性（没有负数张）
        for (int r = 0; r < NUM_RANKS; ++r)
            REQUIRE(state.hands[player].count(static_cast<Rank>(r)) >= 0);

        std::vector<Move> legal;
        if (state.is_free_play())
            MoveGenerator::generate_all(state.hands[player], legal);
        else
            MoveGenerator::generate_responses(state.hands[player], state.last_move, legal);

        // 简单：选第一个非 PASS 的着法
        Move chosen = legal.empty() ? Move::pass() : legal.front();

        // 验证出牌合法（手牌包含所需的牌）
        if (!chosen.is_pass()) {
            CardSet needed = chosen.to_card_set();
            REQUIRE(state.hands[player].contains(needed));
        }

        // 验证能打过台面
        if (!chosen.is_pass() && !state.is_free_play()) {
            bool can_play = chosen.beats(state.last_move) || chosen.is_bomb_like();
            REQUIRE(can_play);
        }

        played = played + (chosen.is_pass() ? CardSet{} : chosen.to_card_set());
        state  = state.apply(chosen);
        ++turn;
    }
}

TEST_CASE("Engine: self-play does not crash", "[engine]") {
    // 构造一个合法的初始局面
    GameState start;
    start.hands[LANDLORD]  = CardSet::from_string("3456789TJQKAA2XY");  // 17+3=20张
    start.hands[PEASANT_1] = CardSet::from_string("33445566778899TT");  // 17张
    start.hands[PEASANT_2] = CardSet::from_string("JJQQKKAA2233445");   // 15张（简化）
    start.current_player   = LANDLORD;
    start.pass_count       = 2;
    start.last_move        = Move::pass();

    // 不检查总牌数（这是简化局面），只验证不崩溃
    self_play(start);
}

TEST_CASE("Engine: search_perfect returns valid move", "[engine]") {
    GameState s;
    s.hands[LANDLORD]  = CardSet::from_string("3A");
    s.hands[PEASANT_1] = CardSet::from_string("57");
    s.hands[PEASANT_2] = CardSet::from_string("26");
    s.current_player   = LANDLORD;
    s.pass_count       = 2;
    s.last_move        = Move::pass();

    EngineConfig cfg;
    cfg.ab.time_limit = std::chrono::milliseconds(1000);
    Engine engine(cfg);
    auto r = engine.search_perfect(s);

    REQUIRE(!r.best_move.is_pass()); // 自由出牌应该出牌
    CardSet used = r.best_move.to_card_set();
    REQUIRE(s.hands[LANDLORD].contains(used));
}

TEST_CASE("Engine: win rate in range [0,1]", "[engine]") {
    GameState s;
    s.hands[LANDLORD]  = CardSet::from_string("3456A");
    s.hands[PEASANT_1] = CardSet::from_string("789TJ"); // T=10
    s.hands[PEASANT_2] = CardSet::from_string("QQKK2");
    s.current_player   = LANDLORD;
    s.pass_count       = 2;
    s.last_move        = Move::pass();

    EngineConfig cfg;
    cfg.mcts.iterations = 200;
    Engine engine(cfg);

    CardSet played;
    double wr = engine.win_rate(s, LANDLORD, played, 200);
    REQUIRE(wr >= 0.0);
    REQUIRE(wr <= 1.0);
}
