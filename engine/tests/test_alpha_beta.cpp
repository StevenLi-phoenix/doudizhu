#include <catch2/catch_test_macros.hpp>
#include "doudizhu/alpha_beta.h"
#include "doudizhu/game_state.h"

using namespace doudizhu;

static GameState make_state(const char* h0, const char* h1, const char* h2,
                             int player = LANDLORD, bool free_play = true) {
    GameState s;
    s.hands[0] = CardSet::from_string(h0);
    s.hands[1] = CardSet::from_string(h1);
    s.hands[2] = CardSet::from_string(h2);
    s.current_player   = static_cast<uint8_t>(player);
    s.pass_count       = free_play ? 2 : 0;
    s.last_move        = Move::pass();
    s.last_move_player = LANDLORD;
    return s;
}

TEST_CASE("AlphaBeta: landlord wins with last card", "[alpha_beta]") {
    // 地主只剩 A（最大单），农民有多张，地主先出
    auto s = make_state("A", "23", "45");
    ABConfig cfg;
    cfg.time_limit = std::chrono::milliseconds(2000);
    AlphaBetaSearch ab(cfg);
    auto r = ab.search(s);
    REQUIRE(r.value == WIN_SCORE);
    REQUIRE(r.best_move.type == MOVE_SOLO);
    REQUIRE(r.best_move.rank == RANK_A);
}

TEST_CASE("AlphaBeta: rocket wins immediately", "[alpha_beta]") {
    // 地主只剩火箭，任何时候出必胜
    auto s = make_state("XY", "33", "44");
    ABConfig cfg;
    cfg.time_limit = std::chrono::milliseconds(2000);
    AlphaBetaSearch ab(cfg);
    auto r = ab.search(s);
    REQUIRE(r.value == WIN_SCORE);
    REQUIRE(r.best_move.type == MOVE_ROCKET);
}

TEST_CASE("AlphaBeta: peasant wins endgame", "[alpha_beta]") {
    // 农民1只剩2（单张），地主1张3，农民2一张4
    // 轮到农民1自由出，农民赢
    GameState s;
    s.hands[LANDLORD]  = CardSet::from_string("3");
    s.hands[PEASANT_1] = CardSet::from_string("2");
    s.hands[PEASANT_2] = CardSet::from_string("4");
    s.current_player   = PEASANT_1;
    s.pass_count       = 2;
    s.last_move        = Move::pass();

    ABConfig cfg;
    cfg.time_limit = std::chrono::milliseconds(2000);
    AlphaBetaSearch ab(cfg);
    auto r = ab.search(s);
    REQUIRE(r.value == LOSE_SCORE);
}

TEST_CASE("AlphaBeta: bomb beats everything", "[alpha_beta]") {
    // 地主有炸弹，农民1出A，地主用炸弹打过然后清手
    GameState s;
    s.hands[LANDLORD]  = CardSet::from_string("3333");
    s.hands[PEASANT_1] = CardSet::from_string("A");
    s.hands[PEASANT_2] = CardSet::from_string("2");
    s.current_player   = LANDLORD;
    s.pass_count       = 2; // 地主自由出牌
    s.last_move        = Move::pass();

    ABConfig cfg;
    cfg.time_limit = std::chrono::milliseconds(2000);
    AlphaBetaSearch ab(cfg);
    auto r = ab.search(s);
    REQUIRE(r.value == WIN_SCORE);
    REQUIRE(r.best_move.type == MOVE_BOMB);
}

TEST_CASE("AlphaBeta: deterministic result", "[alpha_beta]") {
    auto s = make_state("3A", "57", "26");
    ABConfig cfg;
    cfg.time_limit = std::chrono::milliseconds(2000);
    AlphaBetaSearch ab1(cfg), ab2(cfg);
    auto r1 = ab1.search(s);
    auto r2 = ab2.search(s);
    REQUIRE(r1.value == r2.value);
}
