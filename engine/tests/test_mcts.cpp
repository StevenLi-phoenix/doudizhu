#include <catch2/catch_test_macros.hpp>
#include "doudizhu/mcts.h"

using namespace doudizhu;

TEST_CASE("MCTS: trivially winning position converges to high win rate", "[mcts]") {
    // 地主只有火箭，必胜（任何出牌均可）
    GameState s;
    s.hands[LANDLORD]  = CardSet::from_string("XY");
    s.hands[PEASANT_1] = CardSet::from_string("33");
    s.hands[PEASANT_2] = CardSet::from_string("44");
    s.current_player   = LANDLORD;
    s.pass_count       = 2;
    s.last_move        = Move::pass();

    MCTSConfig cfg;
    cfg.iterations = 500;
    cfg.seed       = 42;
    MCTSSearch mcts(cfg);

    CardSet played;
    auto r = mcts.search(s, LANDLORD, played);
    REQUIRE(r.win_rate > 0.8);
    // XY 手中三种出牌（SJ单、BJ单、火箭）都必胜，选哪个都合法
    bool valid_win_move = (r.best_move.type == MOVE_ROCKET ||
                           r.best_move.type == MOVE_SOLO);
    REQUIRE(valid_win_move);
}

TEST_CASE("MCTS: returns valid move", "[mcts]") {
    GameState s;
    s.hands[LANDLORD]  = CardSet::from_string("3456TJQA"); // T=10
    s.hands[PEASANT_1] = CardSet::from_string("33445566");
    s.hands[PEASANT_2] = CardSet::from_string("778899TJ"); // T=10, not '0'
    s.current_player   = LANDLORD;
    s.pass_count       = 2;
    s.last_move        = Move::pass();

    MCTSConfig cfg;
    cfg.iterations = 200;
    cfg.seed       = 123;
    MCTSSearch mcts(cfg);

    CardSet played;
    auto r = mcts.search(s, LANDLORD, played);

    REQUIRE(!r.best_move.is_pass());
    CardSet used = r.best_move.to_card_set();
    REQUIRE(s.hands[LANDLORD].contains(used));
}

TEST_CASE("MCTS: win rate calculation - landlord wins with last card", "[mcts]") {
    // 地主只有3，打出后手牌清空 -> 地主赢
    GameState s;
    s.hands[LANDLORD]  = CardSet::from_string("3");
    s.hands[PEASANT_1] = CardSet::from_string("A");
    s.hands[PEASANT_2] = CardSet::from_string("2");
    s.current_player   = LANDLORD;
    s.pass_count       = 2;
    s.last_move        = Move::pass();

    MCTSConfig cfg;
    cfg.iterations = 300;
    cfg.seed       = 1;
    MCTSSearch mcts(cfg);

    CardSet played;
    double wr = mcts.win_rate(s, LANDLORD, played, 300);
    // 地主出3清空手牌即胜，胜率应该高
    REQUIRE(wr > 0.8);
}

TEST_CASE("MCTS: peasant team advantage", "[mcts]") {
    // 农民1只剩A，轮到农民1自由出牌，打出后清空 -> 农民赢
    GameState s;
    s.hands[LANDLORD]  = CardSet::from_string("34");
    s.hands[PEASANT_1] = CardSet::from_string("A");
    s.hands[PEASANT_2] = CardSet::from_string("K");
    s.current_player   = PEASANT_1;
    s.pass_count       = 2; // 自由出牌
    s.last_move        = Move::pass();
    s.last_move_player = LANDLORD;

    MCTSConfig cfg;
    cfg.iterations = 300;
    cfg.seed       = 2;
    MCTSSearch mcts(cfg);

    CardSet played;
    // 从农民1视角
    double wr = mcts.win_rate(s, PEASANT_1, played, 200);
    // 农民1出A即清手，农民赢，胜率应高
    REQUIRE(wr > 0.8);
}
