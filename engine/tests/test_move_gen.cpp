#include <catch2/catch_test_macros.hpp>
#include "doudizhu/move_gen.h"
#include <algorithm>

using namespace doudizhu;

static bool has_move(const std::vector<Move>& moves, MoveType t, int rank, int len = 1) {
    for (auto& m : moves)
        if (m.type == t && m.rank == rank && m.length == len) return true;
    return false;
}

TEST_CASE("MoveGen: single card hand", "[move_gen]") {
    CardSet hand = CardSet::from_string("A");
    std::vector<Move> moves;
    MoveGenerator::generate_all(hand, moves);
    REQUIRE(moves.size() == 1);
    REQUIRE(moves[0].type == MOVE_SOLO);
    REQUIRE(moves[0].rank == RANK_A);
}

TEST_CASE("MoveGen: pair", "[move_gen]") {
    CardSet hand = CardSet::from_string("AA");
    std::vector<Move> moves;
    MoveGenerator::generate_all(hand, moves);
    // 应有 solo A x2 + pair A
    bool found_pair = false, found_solo = false;
    for (auto& m : moves) {
        if (m.type == MOVE_PAIR && m.rank == RANK_A) found_pair = true;
        if (m.type == MOVE_SOLO && m.rank == RANK_A) found_solo = true;
    }
    REQUIRE(found_pair);
    REQUIRE(found_solo);
}

TEST_CASE("MoveGen: bomb", "[move_gen]") {
    CardSet hand = CardSet::from_string("JJJJ");
    std::vector<Move> moves;
    MoveGenerator::generate_all(hand, moves);
    REQUIRE(has_move(moves, MOVE_BOMB, RANK_J));
    REQUIRE(has_move(moves, MOVE_TRIO, RANK_J));
    REQUIRE(has_move(moves, MOVE_PAIR, RANK_J));
    REQUIRE(has_move(moves, MOVE_SOLO, RANK_J));
}

TEST_CASE("MoveGen: rocket", "[move_gen]") {
    CardSet hand = CardSet::from_string("XY");
    std::vector<Move> moves;
    MoveGenerator::generate_all(hand, moves);
    bool found_rocket = false;
    for (auto& m : moves)
        if (m.type == MOVE_ROCKET) found_rocket = true;
    REQUIRE(found_rocket);
}

TEST_CASE("MoveGen: chain solo (shunzi)", "[move_gen]") {
    CardSet hand = CardSet::from_string("34567");
    std::vector<Move> moves;
    MoveGenerator::generate_all(hand, moves);
    REQUIRE(has_move(moves, MOVE_CHAIN_SOLO, RANK_3, 5));
}

TEST_CASE("MoveGen: chain pair (liandui)", "[move_gen]") {
    CardSet hand = CardSet::from_string("334455");
    std::vector<Move> moves;
    MoveGenerator::generate_all(hand, moves);
    REQUIRE(has_move(moves, MOVE_CHAIN_PAIR, RANK_3, 3));
}

TEST_CASE("MoveGen: trio + solo", "[move_gen]") {
    CardSet hand = CardSet::from_string("3334");
    std::vector<Move> moves;
    MoveGenerator::generate_all(hand, moves);
    bool found_ts = false;
    for (auto& m : moves)
        if (m.type == MOVE_TRIO_SOLO && m.rank == RANK_3 &&
            m.num_kickers == 1 && m.kickers[0] == RANK_4)
            found_ts = true;
    REQUIRE(found_ts);
}

TEST_CASE("MoveGen: trio + pair", "[move_gen]") {
    CardSet hand = CardSet::from_string("33355");
    std::vector<Move> moves;
    MoveGenerator::generate_all(hand, moves);
    bool found_tp = false;
    for (auto& m : moves)
        if (m.type == MOVE_TRIO_PAIR && m.rank == RANK_3 &&
            m.num_kickers == 1 && m.kickers[0] == RANK_5)
            found_tp = true;
    REQUIRE(found_tp);
}

TEST_CASE("MoveGen: airplane solo", "[move_gen]") {
    CardSet hand = CardSet::from_string("33344456");
    std::vector<Move> moves;
    MoveGenerator::generate_all(hand, moves);
    bool found_air = false;
    for (auto& m : moves)
        if (m.type == MOVE_AIRPLANE_SOLO && m.rank == RANK_3 && m.length == 2)
            found_air = true;
    REQUIRE(found_air);
}

TEST_CASE("MoveGen: response - must beat pair", "[move_gen]") {
    CardSet hand = CardSet::from_string("5566AAXY");
    Move to_beat = Move::pair(RANK_5);
    std::vector<Move> moves;
    MoveGenerator::generate_responses(hand, to_beat, moves);

    // 应包含 PASS
    bool has_pass = false;
    for (auto& m : moves) if (m.is_pass()) has_pass = true;
    REQUIRE(has_pass);

    // 应包含比 5 大的对子（66, AA）
    REQUIRE(has_move(moves, MOVE_PAIR, RANK_6));
    REQUIRE(has_move(moves, MOVE_PAIR, RANK_A));
    // 不应包含 55（未打过）
    for (auto& m : moves)
        REQUIRE(!(m.type == MOVE_PAIR && m.rank == RANK_5));

    // 应可以出火箭
    bool has_rocket = false;
    for (auto& m : moves) if (m.type == MOVE_ROCKET) has_rocket = true;
    REQUIRE(has_rocket);
}

TEST_CASE("MoveGen: response - beat chain solo", "[move_gen]") {
    // 台面：34567（顺子5张起点3）
    // 手牌：45678（顺子5张起点4，可以打过）
    CardSet hand = CardSet::from_string("45678");
    Move to_beat = Move::chain_solo(RANK_3, 5);
    std::vector<Move> moves;
    MoveGenerator::generate_responses(hand, to_beat, moves);

    REQUIRE(has_move(moves, MOVE_CHAIN_SOLO, RANK_4, 5));
}

TEST_CASE("MoveGen: no move on rocket", "[move_gen]") {
    CardSet hand = CardSet::from_string("3333AAAA");
    Move to_beat = Move::rocket();
    std::vector<Move> moves;
    MoveGenerator::generate_responses(hand, to_beat, moves);
    // 火箭只能 PASS
    for (auto& m : moves)
        REQUIRE(m.is_pass());
}

TEST_CASE("MoveGen: four + two solo", "[move_gen]") {
    // 没有四张的手牌：三张3+4+5，不应生成四带二
    CardSet hand_no_bomb = CardSet::from_string("33345");
    std::vector<Move> moves;
    MoveGenerator::generate_all(hand_no_bomb, moves);
    for (auto& m : moves)
        REQUIRE(m.type != MOVE_FOUR_TWO_SOLO);

    // 有四张3的手牌：应生成四带二
    CardSet hand3 = CardSet::from_string("3333AK");
    std::vector<Move> moves3;
    MoveGenerator::generate_all(hand3, moves3);
    bool found = false;
    for (auto& m : moves3)
        if (m.type == MOVE_FOUR_TWO_SOLO && m.rank == RANK_3) found = true;
    REQUIRE(found);
}
