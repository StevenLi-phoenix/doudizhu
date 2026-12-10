#include "doudizhu/card_set.h"
#include <stdexcept>
#include <algorithm>

namespace doudizhu {

CardSet::CardSet(uint64_t raw) : data_(raw), total_(0) {
    for (int r = 0; r < NUM_RANKS; ++r)
        total_ += static_cast<int>((raw >> (r * BITS)) & FIELD);
}

int CardSet::count(Rank r) const {
    return static_cast<int>((data_ >> (static_cast<int>(r) * BITS)) & FIELD);
}

void CardSet::add(Rank r, int n) {
    data_ += static_cast<uint64_t>(n) << (static_cast<int>(r) * BITS);
    total_ += n;
}

void CardSet::remove(Rank r, int n) {
    data_ -= static_cast<uint64_t>(n) << (static_cast<int>(r) * BITS);
    total_ -= n;
}

// 并行比较技巧：检测每个 3-bit 字段是否 >= n
// 对于 n=1: 字段非零即可
// 对于 n=2,3,4: 利用减法溢出借位检测
uint16_t CardSet::has_at_least(int n) const {
    uint16_t result = 0;
    uint64_t d = data_;
    for (int r = 0; r < NUM_RANKS; ++r) {
        int c = static_cast<int>((d >> (r * BITS)) & FIELD);
        if (c >= n)
            result |= static_cast<uint16_t>(1u << r);
    }
    return result;
}

CardSet CardSet::operator+(const CardSet& o) const {
    CardSet res;
    res.data_  = data_ + o.data_;
    res.total_ = total_ + o.total_;
    return res;
}

CardSet CardSet::operator-(const CardSet& o) const {
    CardSet res;
    res.data_  = data_ - o.data_;
    res.total_ = total_ - o.total_;
    return res;
}

bool CardSet::contains(const CardSet& o) const {
    for (int r = 0; r < NUM_RANKS; ++r)
        if (count(static_cast<Rank>(r)) < o.count(static_cast<Rank>(r)))
            return false;
    return true;
}

char CardSet::rank_to_char(Rank r) {
    switch (r) {
        case RANK_3:  return '3';
        case RANK_4:  return '4';
        case RANK_5:  return '5';
        case RANK_6:  return '6';
        case RANK_7:  return '7';
        case RANK_8:  return '8';
        case RANK_9:  return '9';
        case RANK_10: return 'T';
        case RANK_J:  return 'J';
        case RANK_Q:  return 'Q';
        case RANK_K:  return 'K';
        case RANK_A:  return 'A';
        case RANK_2:  return '2';
        case RANK_SMALL_JOKER: return 'X';
        case RANK_BIG_JOKER:   return 'Y';
        default: return '?';
    }
}

Rank CardSet::char_to_rank(char c) {
    switch (c) {
        case '3': return RANK_3;
        case '4': return RANK_4;
        case '5': return RANK_5;
        case '6': return RANK_6;
        case '7': return RANK_7;
        case '8': return RANK_8;
        case '9': return RANK_9;
        case 'T': return RANK_10;
        case 'J': return RANK_J;
        case 'Q': return RANK_Q;
        case 'K': return RANK_K;
        case 'A': return RANK_A;
        case '2': return RANK_2;
        case 'X': return RANK_SMALL_JOKER;
        case 'Y': return RANK_BIG_JOKER;
        default:  throw std::invalid_argument(std::string("unknown rank char: ") + c);
    }
}

std::string CardSet::to_string() const {
    std::string s;
    for (int r = 0; r < NUM_RANKS; ++r) {
        int c = count(static_cast<Rank>(r));
        for (int i = 0; i < c; ++i)
            s += rank_to_char(static_cast<Rank>(r));
    }
    return s;
}

CardSet CardSet::from_string(std::string_view s) {
    CardSet cs;
    for (char c : s)
        cs.add(char_to_rank(c));
    return cs;
}

CardSet CardSet::full_deck() {
    CardSet cs;
    for (int r = 0; r < static_cast<int>(RANK_SMALL_JOKER); ++r)
        cs.add(static_cast<Rank>(r), 4);
    cs.add(RANK_SMALL_JOKER, 1);
    cs.add(RANK_BIG_JOKER, 1);
    return cs;
}

// xorshift64 伪随机数
static uint64_t xorshift64(uint64_t& s) {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return s;
}

CardSet CardSet::deal_out(int n, uint64_t& rng_state) const {
    // 展开为点数列表，随机选 n 个
    std::vector<Rank> pool;
    pool.reserve(total_);
    for (int r = 0; r < NUM_RANKS; ++r) {
        int c = count(static_cast<Rank>(r));
        for (int i = 0; i < c; ++i)
            pool.push_back(static_cast<Rank>(r));
    }
    // Fisher-Yates 前 n 个
    for (int i = 0; i < n; ++i) {
        uint64_t rnd = xorshift64(rng_state);
        int j = i + static_cast<int>(rnd % static_cast<uint64_t>(pool.size() - i));
        std::swap(pool[i], pool[j]);
    }
    CardSet result;
    for (int i = 0; i < n; ++i)
        result.add(pool[i]);
    return result;
}

} // namespace doudizhu
