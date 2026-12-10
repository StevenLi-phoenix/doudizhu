#include <catch2/catch_test_macros.hpp>
#include "doudizhu/game_state.h"

using namespace doudizhu;

static GameState make_state(const char* h0, const char* h1, const char* h2) {
    GameState s;
    s.hands[0] = CardSet::from_string(h0);
    s.hands[1] = CardSet::from_string(h1);
    s.hands[2] = CardSet::from_string(h2);
    s.current_player  = LANDLORD;
    s.pass_count      = 0;
    s.last_move       = Move::pass();
    s.last_move_player = LANDLORD;
    return s;
}

TEST_CASE("GameState: apply solo move", "[game_state]") {
    auto s = make_state("3A", "55", "77");
    Move m = Move::solo(RANK_3);
    auto next = s.apply(m);

    REQUIRE(next.hands[0].total() == 1);
    REQUIRE(next.hands[0].count(RANK_3) == 0);
    REQUIRE(next.hands[0].count(RANK_A) == 1);
    REQUIRE(next.current_player == PEASANT_1);
    REQUIRE(next.last_move == m);
    REQUIRE(next.pass_count == 0);
}

TEST_CASE("GameState: pass increments count", "[game_state]") {
    auto s = make_state("3A", "55", "77");
    // 地主出单3
    Move play = Move::solo(RANK_3);
    auto s1 = s.apply(play);
    // 农民1 PASS
    auto s2 = s1.apply(Move::pass());
    REQUIRE(s2.pass_count == 1);
    REQUIRE(s2.current_player == PEASANT_2);
    // 农民2 PASS → 控制权回到地主（上一个出牌者）
    auto s3 = s2.apply(Move::pass());
    REQUIRE(s3.pass_count == 0);
    REQUIRE(s3.current_player == LANDLORD);
    REQUIRE(s3.is_free_play()); // 台面清空
}

TEST_CASE("GameState: terminal when hand empty", "[game_state]") {
    auto s = make_state("3", "55", "77");
    REQUIRE(!s.is_terminal());
    auto next = s.apply(Move::solo(RANK_3));
    REQUIRE(next.is_terminal());
    REQUIRE(next.winner() == LANDLORD);
}

TEST_CASE("GameState: peasant wins when they empty hand", "[game_state]") {
    GameState s;
    s.hands[0] = CardSet::from_string("A");
    s.hands[1] = CardSet::from_string("2");
    s.hands[2] = CardSet::from_string("3");
    s.current_player   = PEASANT_1;
    s.pass_count       = 2; // 自由出牌
    s.last_move        = Move::pass();
    s.last_move_player = LANDLORD;

    auto next = s.apply(Move::solo(RANK_2));
    REQUIRE(next.is_terminal());
    REQUIRE(next.winner() == 1); // 农民赢
}

TEST_CASE("GameState: hash changes with different states", "[game_state]") {
    auto s1 = make_state("3A", "55", "77");
    auto s2 = make_state("33", "55", "77");
    REQUIRE(s1.hash() != s2.hash());
}

TEST_CASE("GameState: is_free_play on start", "[game_state]") {
    auto s = make_state("3", "5", "7");
    REQUIRE(s.is_free_play()); // 初始台面为 PASS
}
