#include "doudizhu/move.h"
#include <sstream>
#include <cstring>

namespace doudizhu {

// ---- 工厂方法 ----

Move Move::pass() {
    return Move{};
}

Move Move::solo(Rank r) {
    Move m;
    m.type   = MOVE_SOLO;
    m.rank   = static_cast<uint8_t>(r);
    m.length = 1;
    return m;
}

Move Move::pair(Rank r) {
    Move m;
    m.type   = MOVE_PAIR;
    m.rank   = static_cast<uint8_t>(r);
    m.length = 1;
    return m;
}

Move Move::trio(Rank r) {
    Move m;
    m.type   = MOVE_TRIO;
    m.rank   = static_cast<uint8_t>(r);
    m.length = 1;
    return m;
}

Move Move::trio_solo(Rank r, Rank kicker) {
    Move m;
    m.type        = MOVE_TRIO_SOLO;
    m.rank        = static_cast<uint8_t>(r);
    m.length      = 1;
    m.kickers[0]  = static_cast<uint8_t>(kicker);
    m.num_kickers = 1;
    return m;
}

Move Move::trio_pair(Rank r, Rank kicker_pair) {
    Move m;
    m.type        = MOVE_TRIO_PAIR;
    m.rank        = static_cast<uint8_t>(r);
    m.length      = 1;
    m.kickers[0]  = static_cast<uint8_t>(kicker_pair);
    m.num_kickers = 1;
    return m;
}

Move Move::chain_solo(Rank start, int length) {
    Move m;
    m.type   = MOVE_CHAIN_SOLO;
    m.rank   = static_cast<uint8_t>(start);
    m.length = static_cast<uint8_t>(length);
    return m;
}

Move Move::chain_pair(Rank start, int length) {
    Move m;
    m.type   = MOVE_CHAIN_PAIR;
    m.rank   = static_cast<uint8_t>(start);
    m.length = static_cast<uint8_t>(length);
    return m;
}

Move Move::chain_trio(Rank start, int length) {
    Move m;
    m.type   = MOVE_CHAIN_TRIO;
    m.rank   = static_cast<uint8_t>(start);
    m.length = static_cast<uint8_t>(length);
    return m;
}

Move Move::bomb(Rank r) {
    Move m;
    m.type   = MOVE_BOMB;
    m.rank   = static_cast<uint8_t>(r);
    m.length = 1;
    return m;
}

Move Move::rocket() {
    Move m;
    m.type   = MOVE_ROCKET;
    m.rank   = static_cast<uint8_t>(RANK_SMALL_JOKER);
    m.length = 2;
    return m;
}

// ---- beats ----

bool Move::beats(const Move& other) const {
    if (other.is_pass()) return !is_pass(); // 台面为空时任意非 PASS 均可
    if (is_pass()) return false;
    // 火箭打一切
    if (type == MOVE_ROCKET) return true;
    if (other.type == MOVE_ROCKET) return false;
    // 炸弹打非炸弹，或更大的炸弹
    if (type == MOVE_BOMB) {
        if (other.type == MOVE_BOMB)
            return rank > other.rank;
        return true; // 炸弹打非炸弹
    }
    if (other.type == MOVE_BOMB) return false;
    // 同类型比较（包含飞机/三带等，用 rank 和 length 比较）
    if (type != other.type) return false;
    if (length != other.length) return false;
    return rank > other.rank;
}

// ---- to_card_set ----

CardSet Move::to_card_set() const {
    CardSet cs;
    auto r = static_cast<Rank>(rank);
    switch (type) {
        case MOVE_PASS:   break;
        case MOVE_SOLO:   cs.add(r, 1); break;
        case MOVE_PAIR:   cs.add(r, 2); break;
        case MOVE_TRIO:   cs.add(r, 3); break;
        case MOVE_TRIO_SOLO:
            cs.add(r, 3);
            cs.add(static_cast<Rank>(kickers[0]), 1);
            break;
        case MOVE_TRIO_PAIR:
            cs.add(r, 3);
            cs.add(static_cast<Rank>(kickers[0]), 2);
            break;
        case MOVE_CHAIN_SOLO:
            for (int i = 0; i < length; ++i)
                cs.add(static_cast<Rank>(rank + i), 1);
            break;
        case MOVE_CHAIN_PAIR:
            for (int i = 0; i < length; ++i)
                cs.add(static_cast<Rank>(rank + i), 2);
            break;
        case MOVE_CHAIN_TRIO:
            for (int i = 0; i < length; ++i)
                cs.add(static_cast<Rank>(rank + i), 3);
            break;
        case MOVE_AIRPLANE_SOLO:
            for (int i = 0; i < length; ++i)
                cs.add(static_cast<Rank>(rank + i), 3);
            for (int i = 0; i < num_kickers; ++i)
                cs.add(static_cast<Rank>(kickers[i]), 1);
            break;
        case MOVE_AIRPLANE_PAIR:
            for (int i = 0; i < length; ++i)
                cs.add(static_cast<Rank>(rank + i), 3);
            for (int i = 0; i < num_kickers; ++i)
                cs.add(static_cast<Rank>(kickers[i]), 2);
            break;
        case MOVE_FOUR_TWO_SOLO:
            cs.add(r, 4);
            for (int i = 0; i < 2; ++i)
                cs.add(static_cast<Rank>(kickers[i]), 1);
            break;
        case MOVE_FOUR_TWO_PAIR:
            cs.add(r, 4);
            for (int i = 0; i < 2; ++i)
                cs.add(static_cast<Rank>(kickers[i]), 2);
            break;
        case MOVE_BOMB:   cs.add(r, 4); break;
        case MOVE_ROCKET:
            cs.add(RANK_SMALL_JOKER, 1);
            cs.add(RANK_BIG_JOKER, 1);
            break;
        default: break;
    }
    return cs;
}

// ---- 编码/解码（置换表用）----
// 格式：bits[3:0]=type, bits[7:4]=rank, bits[11:8]=length,
//        bits[14:12]=num_kickers, bits[19:15]..=kickers

uint32_t Move::encode() const {
    uint32_t v = 0;
    v |= (static_cast<uint32_t>(type)        & 0xF);
    v |= (static_cast<uint32_t>(rank)         & 0xF) << 4;
    v |= (static_cast<uint32_t>(length)       & 0xF) << 8;
    v |= (static_cast<uint32_t>(num_kickers)  & 0x7) << 12;
    for (int i = 0; i < num_kickers && i < 5; ++i)
        v |= (static_cast<uint32_t>(kickers[i]) & 0xF) << (15 + i * 4);
    return v;
}

Move Move::decode(uint32_t code) {
    Move m;
    m.type        = static_cast<MoveType>(code & 0xF);
    m.rank        = static_cast<uint8_t>((code >> 4) & 0xF);
    m.length      = static_cast<uint8_t>((code >> 8) & 0xF);
    m.num_kickers = static_cast<uint8_t>((code >> 12) & 0x7);
    for (int i = 0; i < m.num_kickers && i < 5; ++i)
        m.kickers[i] = static_cast<uint8_t>((code >> (15 + i * 4)) & 0xF);
    return m;
}

// ---- to_string ----

static const char* move_type_name[] = {
    "PASS","SOLO","PAIR","TRIO","TRIO+S","TRIO+P",
    "CHAIN_S","CHAIN_P","CHAIN_T","AIR+S","AIR+P",
    "4+2S","4+2P","BOMB","ROCKET"
};

std::string Move::to_string() const {
    if (is_pass()) return "PASS";
    std::ostringstream ss;
    ss << move_type_name[type];
    ss << "(" << static_cast<int>(rank);
    if (length > 1) ss << "x" << static_cast<int>(length);
    if (num_kickers > 0) {
        ss << "+";
        for (int i = 0; i < num_kickers; ++i) {
            if (i) ss << ",";
            ss << static_cast<int>(kickers[i]);
        }
    }
    ss << ")";
    return ss.str();
}

bool Move::operator==(const Move& o) const {
    if (type != o.type || rank != o.rank || length != o.length ||
        num_kickers != o.num_kickers) return false;
    for (int i = 0; i < num_kickers; ++i)
        if (kickers[i] != o.kickers[i]) return false;
    return true;
}

} // namespace doudizhu
