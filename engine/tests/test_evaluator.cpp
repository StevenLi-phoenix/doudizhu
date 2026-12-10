#include <catch2/catch_test_macros.hpp>
#include "doudizhu/evaluator.h"

using namespace doudizhu;

TEST_CASE("Evaluator: empty hand scores max", "[evaluator]") {
    CardSet empty;
    int score = Evaluator::evaluate_hand(empty);
    REQUIRE(score == 2000);
}

TEST_CASE("Evaluator: decompose single card = 1 move", "[evaluator]") {
    CardSet hand = CardSet::from_string("A");
    auto d = Evaluator::decompose(hand);
    REQUIRE(d.num_moves == 1);
}

TEST_CASE("Evaluator: decompose pair = 1 move", "[evaluator]") {
    CardSet hand = CardSet::from_string("AA");
    auto d = Evaluator::decompose(hand);
    REQUIRE(d.num_moves == 1);
}

TEST_CASE("Evaluator: decompose chain = 1 move", "[evaluator]") {
    CardSet hand = CardSet::from_string("34567");
    auto d = Evaluator::decompose(hand);
    REQUIRE(d.num_moves == 1);
    REQUIRE(d.num_chains >= 1);
}

TEST_CASE("Evaluator: bomb in hand increases score", "[evaluator]") {
    CardSet with_bomb    = CardSet::from_string("3333A");
    CardSet without_bomb = CardSet::from_string("3456A");
    REQUIRE(Evaluator::evaluate_hand(with_bomb) > Evaluator::evaluate_hand(without_bomb));
}

TEST_CASE("Evaluator: can_win_immediately - one card", "[evaluator]") {
    CardSet hand = CardSet::from_string("A");
    Move to_beat = Move::pass();
    REQUIRE(Evaluator::can_win_immediately(hand, to_beat));
}

TEST_CASE("Evaluator: can_win_immediately - cannot win", "[evaluator]") {
    CardSet hand = CardSet::from_string("3A");
    Move to_beat = Move::pass();
    REQUIRE(!Evaluator::can_win_immediately(hand, to_beat));
}

TEST_CASE("Evaluator: can_win_immediately - chain wins", "[evaluator]") {
    CardSet hand = CardSet::from_string("34567");
    Move to_beat = Move::pass();
    REQUIRE(Evaluator::can_win_immediately(hand, to_beat));
}
