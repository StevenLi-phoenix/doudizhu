#include <catch2/catch_test_macros.hpp>
#include "doudizhu/card_set.h"

using namespace doudizhu;

TEST_CASE("CardSet basic add/remove", "[card_set]") {
    CardSet cs;
    REQUIRE(cs.empty());
    REQUIRE(cs.total() == 0);

    cs.add(RANK_3, 2);
    REQUIRE(cs.count(RANK_3) == 2);
    REQUIRE(cs.total() == 2);

    cs.add(RANK_A, 1);
    REQUIRE(cs.total() == 3);

    cs.remove(RANK_3, 1);
    REQUIRE(cs.count(RANK_3) == 1);
    REQUIRE(cs.total() == 2);
}

TEST_CASE("CardSet threshold masks", "[card_set]") {
    CardSet cs;
    cs.add(RANK_3, 4);
    cs.add(RANK_4, 3);
    cs.add(RANK_5, 2);
    cs.add(RANK_6, 1);

    uint16_t h1 = cs.has1();
    uint16_t h2 = cs.has2();
    uint16_t h3 = cs.has3();
    uint16_t h4 = cs.has4();

    REQUIRE((h1 >> RANK_3) & 1);
    REQUIRE((h1 >> RANK_4) & 1);
    REQUIRE((h1 >> RANK_5) & 1);
    REQUIRE((h1 >> RANK_6) & 1);
    REQUIRE(!((h1 >> RANK_7) & 1));

    REQUIRE((h2 >> RANK_3) & 1);
    REQUIRE((h2 >> RANK_4) & 1);
    REQUIRE((h2 >> RANK_5) & 1);
    REQUIRE(!((h2 >> RANK_6) & 1));

    REQUIRE((h3 >> RANK_3) & 1);
    REQUIRE((h3 >> RANK_4) & 1);
    REQUIRE(!((h3 >> RANK_5) & 1));

    REQUIRE((h4 >> RANK_3) & 1);
    REQUIRE(!((h4 >> RANK_4) & 1));
}

TEST_CASE("CardSet full deck", "[card_set]") {
    CardSet deck = CardSet::full_deck();
    REQUIRE(deck.total() == 54);
    for (int r = 0; r < static_cast<int>(RANK_SMALL_JOKER); ++r)
        REQUIRE(deck.count(static_cast<Rank>(r)) == 4);
    REQUIRE(deck.count(RANK_SMALL_JOKER) == 1);
    REQUIRE(deck.count(RANK_BIG_JOKER) == 1);
}

TEST_CASE("CardSet from_string/to_string", "[card_set]") {
    CardSet cs = CardSet::from_string("3344AAKK");
    REQUIRE(cs.count(RANK_3) == 2);
    REQUIRE(cs.count(RANK_4) == 2);
    REQUIRE(cs.count(RANK_A) == 2);
    REQUIRE(cs.count(RANK_K) == 2);
    REQUIRE(cs.total() == 8);

    // to_string 应该按点数顺序输出
    REQUIRE(cs.to_string() == "3344KKAA");
}

TEST_CASE("CardSet set operations", "[card_set]") {
    CardSet a = CardSet::from_string("333444");
    CardSet b = CardSet::from_string("333");
    CardSet diff = a - b;
    REQUIRE(diff.count(RANK_3) == 0);
    REQUIRE(diff.count(RANK_4) == 3);
    REQUIRE(diff.total() == 3);

    CardSet sum = a + b;
    REQUIRE(sum.count(RANK_3) == 6); // 超出实际限制但数学正确
    REQUIRE(sum.total() == 9);

    REQUIRE(a.contains(b));
    REQUIRE(!b.contains(a));
}

TEST_CASE("CardSet jokers", "[card_set]") {
    CardSet cs = CardSet::from_string("XY");
    REQUIRE(cs.count(RANK_SMALL_JOKER) == 1);
    REQUIRE(cs.count(RANK_BIG_JOKER) == 1);
    REQUIRE(cs.total() == 2);
    REQUIRE(cs.to_string() == "XY");
}

TEST_CASE("CardSet equality", "[card_set]") {
    CardSet a = CardSet::from_string("333");
    CardSet b = CardSet::from_string("333");
    CardSet c = CardSet::from_string("444");
    REQUIRE(a == b);
    REQUIRE(a != c);
}
